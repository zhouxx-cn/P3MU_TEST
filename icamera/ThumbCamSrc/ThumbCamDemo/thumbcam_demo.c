/**
 * @file    thumbcam_demo.c
 * @brief   拇指相机 UI 接入 demo：xrssdk 子码流(NV12) -> UI 框架 -> LCD。
 *
 * @details
 *  - 取流：xrssdk 子码流为**不编码的原始 NV12**(VI->VPSS 缩放到屏幕分辨率)，
 *          经 Xrs_Video_StartSubStream() 注册回调后，由 xrssdk 内部取帧线程
 *          直接把 NV12 帧交到 tc_sub_frame_cb()，无需软解码。
 *  - 送 UI：回调里把 NV12 调用 ui_video_refresh() 推给 UI 框架；UI 线程把
 *          "视频底层 + 菜单浮层"合成整帧 240x320 RGB565，经 lcd_flush 回调
 *          Xrs_Lcd_RefreshFrame() 送 LCD。
 *
 *  屏幕/子码流均为 240x320 竖屏(见 UI_PREVIEW_W/UI_PREVIEW_H)。
 */
#include "thumbcam_demo.h"

#include <stdio.h>
#include <string.h>
#include <pthread.h>

/* ui 工程师的 UI 框架 */
#include "ui_main.h"
#include "ui_video.h"
#include "ui_input.h"

/* xrssdk 子码流(NV12)取帧 */
#include "xrs_video.h"
/* xrssdk 板级硬件：物理按键读取 */
#include "xrs_halmod.h"
/* xrssdk LCD 送显 */
#include "xrs_lcd.h"

/* ======================= 物理按键(IPC 三键) =======================
 * S1 呼叫键 / S2 挂断键 / S3 复位键。按键状态统一经 xrssdk 板级硬件接口
 * (Xrs_HalMod_GetResetKeyStatus / Xrs_HalMod_GetCallKeyStatus)读取,
 * 不再直接依赖 zwsdk/Hi_MPP。出参 0=按下(XRS_KEY_PRESSED) 1=松开。 */
#define TC_KEY_PRESSED 0 /* XRS_KEY_PRESSED: 0=按下 */

#define TC_W (UI_PREVIEW_W) /* 240 */
#define TC_H (UI_PREVIEW_H) /* 320 */

static volatile int s_run = 0;

/* ======================= 1) LCD 整帧送显回调 ======================= */
/* UI 框架把合成好的整帧 240x320 RGB565 交给本回调, 经 xrssdk LCD 接口送显。 */
static int tc_lcd_flush(uint8_t *pData, uint32_t size)
{
    return (XRS_OK == Xrs_Lcd_RefreshFrame(pData, size)) ? 0 : -1;
}

/* ======================= 2) xrssdk 子码流回调: NV12 -> UI ======================= */
/* 本回调在 xrssdk 取帧线程上下文执行, 必须快速返回; pData 仅在回调期间有效,
 * ui_video_refresh 内部会拷贝并做 YUV->RGB565 贴图, 线程安全。 */
static void tc_sub_frame_cb(const uint8_t *pData, uint32_t u32Len, uint32_t u32Width, uint32_t u32Height, void *pUser)
{
    static uint32_t s_seq = 0;
    (void)pUser;

    if (NULL == pData || 0 == u32Len)
    {
        return;
    }

    /* 子码流已是紧凑 NV12, 直接推给 UI 框架 */
    ui_video_refresh(UI_PIX_NV12, pData, u32Len, (uint16_t)u32Width, (uint16_t)u32Height, s_seq++);
}

/* ======================= 3) 物理按键扫描(UI 框架弱函数强实现) =======================
 * 用户定义: S1/S2 做选择跳转(上/下), S3 做确认(OK)。
 * 返回"当前按下"的单个逻辑键; 消抖与按下/抬起边沿由 ui_input_key.c 扫描线程统一处理。
 * 本强实现覆盖 libui.a 中 ui_input_key.c 的 __attribute__((weak)) ui_key_scan_hw。 */
ui_key_code_t ui_key_scan_hw(void)
{
    int call = 1, hangup = 1, reset = 1; /* 1=松开 */

    /* S3 复位键 -> 确认(OK), 优先级最高 */
    if (XRS_OK == Xrs_HalMod_GetResetKeyStatus(&reset) && TC_KEY_PRESSED == reset)
    {
        return UI_KEY_OK;
    }

    /* S1 呼叫键 -> 上(UP); S2 挂断键 -> 下(DOWN) */
    if (XRS_OK == Xrs_HalMod_GetCallKeyStatus(&call, &hangup))
    {
        if (TC_KEY_PRESSED == call)
        {
            return UI_KEY_UP;
        }
        if (TC_KEY_PRESSED == hangup)
        {
            return UI_KEY_DOWN;
        }
    }

    return UI_KEY_NONE;
}

/* ======================= 对外入口 ======================= */
int ThumbCamDemo_Start(void)
{
    ui_main_cfg_t cfg;

    if (s_run)
    {
        return 0; /* 已启动 */
    }

    /* 1) 初始化并启动 UI(LVGL 全部在内部 UI 线程) */
    memset(&cfg, 0, sizeof(cfg));
    cfg.lcd_flush = tc_lcd_flush;
    if (UI_OK != ui_main_init(&cfg))
    {
        OPEN_LOG_E("ui_main_init failed");
        return -1;
    }
    ui_main_start();

    /* 2) 启动物理按键源: 本文件强实现 ui_key_scan_hw() 读三键
     *    S1->上(UP)  S2->下(DOWN)  S3->确认(OK); 扫描线程负责消抖与边沿 */
    ui_input_key_start();

    /* 3) 启动 xrssdk 子码流: NV12 经 tc_sub_frame_cb 推给 UI(xrssdk 内部自建取帧线程)。
     *    取流失败不拆 UI: 菜单仍可用按键操作, 仅无视频底图。 */
    if (XRS_OK != Xrs_Video_StartSubStream(tc_sub_frame_cb, NULL))
    {
        OPEN_LOG_E("Xrs_Video_StartSubStream failed, preview disabled");
    }

    /* 开启主码流编码, 音视频帧开始进入 CircleQueue 供录像消费。
    * 注: 生产环境应由录像状态机按需启停, 此处为打通链路在启动时常开。 */
    Xrs_Video_StartEncode();
    OPEN_LOG_I("Xrs_Video_StartEncode success");

    s_run = 1;
    OPEN_LOG_I("ThumbCamDemo started (%dx%d xrssdk sub-stream NV12 -> UI -> LCD)", TC_W, TC_H);
    return 0;
}

void ThumbCamDemo_Stop(void)
{
    if (!s_run)
    {
        return;
    }
    s_run = 0;

    /* 先停子码流取帧(xrssdk 内部 join 取帧线程), 再停 UI */
    Xrs_Video_StopSubStream();

    ui_input_key_stop();
    ui_main_stop();
}
