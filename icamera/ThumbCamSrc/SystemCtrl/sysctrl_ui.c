/**
 * @file    sysctrl_ui.c
 * @brief   系统控制：子码流取帧推流到 UI（NV12 -> ui_video_refresh -> LCD）
 *
 * @details
 *  取流：Xrs_Sdk_Init() 时 xrssdk 已建立 VI->VPSS 通路，子码流通道(240x320)
 *        不编码；本模块在 init 时创建常驻取帧线程，拉模式轮询 xrs_media 的
 *        Xrs_Media_GetSubFrame() 直接取 NV12 帧（xrssdk 不再建线程）。
 *  送 UI：取到帧后调 ui_video_refresh() 推给 UI 框架做视频底图（线程安全，
 *        内部拷贝并做 YUV->RGB565 贴图）；帧数据仅在 Release 前有效，
 *        故先推再 Release，严格配对。
 *
 *  线程模型：init 创建常驻线程（待命，不推流）；start 置使能开始喂流，
 *  stop 置停使能（线程回到待命，不销毁，可再次 start）；uninit 销毁线程。
 *
 *  状态组织：所有控制状态收口在 SYSCTRL_CTRL_S 单实例；后续新增其他模块
 *  控制逻辑（录像、上传等）时，在总状态内扩展对应子结构，不新增散装全局变量。
 */

#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "global_macro.h"
#include "xrs_lcd.h"
#include "xrs_media.h"
#include "ui_main.h"
#include "ui_video.h"

#include "sysctrl_ui.h"
#include "sysctrl_common.h"

/*! 单次取帧阻塞超时（毫秒）：决定 stop 响应的最长延迟 */
#define SC_SUB_PULL_TIMEOUT_MS 100
/*! 取帧异常（通路未就绪/上一帧未释放等）退避时间（毫秒），避免线程空转占满 CPU */
#define SC_PULL_BACKOFF_MS 30

/*! UI 推流子模块控制状态：常驻线程 + 推流使能 */
typedef struct
{
    pthread_mutex_t stMtx;       /* 保护本子结构状态与条件等待 */
    pthread_cond_t stCond;       /* 使能切换/线程退出时唤醒 */
    pthread_t stThread;          /* 常驻取帧线程 */
    int32_t bThreadCreated;      /* 线程已创建（init 成功后置 1） */
    volatile int32_t bThreadRun; /* 线程存活标志（仅 uninit 置 0） */
    int32_t bPushEnable;         /* 推流使能（1=喂流中） */
} SYSCTRL_PUSH_UI_S;

/*! 系统控制总状态：后续新增模块控制逻辑在此扩展子结构 */
typedef struct
{
    SYSCTRL_PUSH_UI_S stPushUi;
} SYSCTRL_CTRL_S;

static SYSCTRL_CTRL_S s_stCtrl = {.stPushUi = {.stMtx = PTHREAD_MUTEX_INITIALIZER, .stCond = PTHREAD_COND_INITIALIZER}};

/**
 * @brief 子码流取帧线程：init 创建常驻，start 后轮询 xrs_media 取 NV12 帧推给 UI
 * @note  Get/Release 必须配对，否则 VPSS 子通道缓冲耗尽会阻塞；
 *        帧数据仅在 Release 前有效，ui_video_refresh 内部会拷贝。
 */
static void *pushstream_thread_entry(void *arg)
{
    (void)arg;
    PRT_TID_NAME("sysctrl_pushstream");

    SYSCTRL_PUSH_UI_S *pstUi = &s_stCtrl.stPushUi;
    uint32_t seq = 0;

    while (pstUi->bThreadRun)
    {
        /* 待命：等推流使能，stop/uninit 时被唤醒 */
        pthread_mutex_lock(&pstUi->stMtx);
        while (!pstUi->bPushEnable && pstUi->bThreadRun)
        {
            pthread_cond_wait(&pstUi->stCond, &pstUi->stMtx);
        }
        int push = (pstUi->bPushEnable && pstUi->bThreadRun);
        pthread_mutex_unlock(&pstUi->stMtx);
        if (!push)
        {
            break; /* 线程退出（uninit） */
        }

        uint8_t *pData = NULL;
        uint32_t len = 0, w = 0, h = 0;

        int ret = Xrs_Media_GetSubFrame(&pData, &len, &w, &h, SC_SUB_PULL_TIMEOUT_MS);
        if (XRS_OK == ret)
        {
            /* stop 可能在取帧阻塞期间到达：已请求停喂则直接还帧不推 */
            pthread_mutex_lock(&pstUi->stMtx);
            int push_now = pstUi->bPushEnable;
            pthread_mutex_unlock(&pstUi->stMtx);

            if (push_now)
            {
                /* 先推(内部拷贝进 UI 双缓冲)再释放，帧数据仅在 Release 前有效 */
                if (UI_OK != ui_video_refresh(UI_PIX_NV12, pData, len, (uint16_t)w, (uint16_t)h, seq++))
                {
                    /* UI 缓冲忙丢弃本帧属正常现象，仅调试观察 */
                    SC_LOG_D("ui busy, frame %u dropped", seq - 1);
                }
            }
            if (XRS_OK != Xrs_Media_ReleaseSubFrame())
            {
                SC_LOG_E("release sub frame failed");
            }
        }

        /* 通路未就绪/状态异常：短暂退避后重试，避免空转占满 CPU */
        select_sleep_msec(SC_PULL_BACKOFF_MS);
    }

    return NULL;
}

int sysctrl_ui_init(void)
{
    /* 初始化并启动 UI(LVGL 全部在内部 UI 线程) */
    ui_main_cfg_t stUiCfg;
    memset(&stUiCfg, 0, sizeof(stUiCfg));

    stUiCfg.lcd_flush = Xrs_Lcd_RefreshFrame;
    if (UI_OK == ui_main_init(&stUiCfg))
    {
        ui_main_start();
    }
    else
    {
        SC_LOG_E("ui_main_init failed, UI & preview disabled");
        return -1;
    }

    /** 初始化并启动 UI 推流子程：init 创建常驻，start 后轮询 xrs_media 取 NV12 帧推给 UI */
    SYSCTRL_PUSH_UI_S *pstUi = &s_stCtrl.stPushUi;
    pthread_mutex_lock(&pstUi->stMtx);
    if (pstUi->bThreadCreated)
    {
        pthread_mutex_unlock(&pstUi->stMtx);
        return 0; /* 已初始化 */
    }

    pstUi->bThreadRun = 1;
    pstUi->bPushEnable = 0;
    if (0 != pthread_create(&pstUi->stThread, NULL, pushstream_thread_entry, NULL))
    {
        pstUi->bThreadRun = 0;
        pthread_mutex_unlock(&pstUi->stMtx);
        SC_LOG_E("create sub pull thread failed");
        return -1;
    }
    pstUi->bThreadCreated = 1;
    pthread_mutex_unlock(&pstUi->stMtx);

    SC_LOG_I("sysctrl init ok (push-ui thread idle)");
    return 0;
}

void sysctrl_ui_uninit(void)
{
    /* 反初始化 UI 推流子程：stop/uninit 时被唤醒 */
    SYSCTRL_PUSH_UI_S *pstUi = &s_stCtrl.stPushUi;
    pthread_mutex_lock(&pstUi->stMtx);
    if (!pstUi->bThreadCreated)
    {
        pthread_mutex_unlock(&pstUi->stMtx);
        return;
    }

    pstUi->bPushEnable = 0;
    pstUi->bThreadRun = 0;
    pthread_cond_signal(&pstUi->stCond); /* 唤醒待命中的线程以便退出 */
    pthread_t stThread = pstUi->stThread;
    pstUi->bThreadCreated = 0;
    pthread_mutex_unlock(&pstUi->stMtx);
    pthread_join(stThread, NULL); /* 线程若在取帧阻塞中，最长约一个取帧超时周期 */

    /** 反初始化 UI(LVGL 全部在内部 UI 线程) */
    ui_main_stop();
    SC_LOG_I("sysctrl uninit");
}

int sysctrl_ui_start_pushstream(void)
{
    SYSCTRL_PUSH_UI_S *pstUi = &s_stCtrl.stPushUi;

    pthread_mutex_lock(&pstUi->stMtx);
    if (!pstUi->bThreadCreated)
    {
        pthread_mutex_unlock(&pstUi->stMtx);
        SC_LOG_E("sysctrl not inited");
        return -1;
    }
    if (pstUi->bPushEnable)
    {
        pthread_mutex_unlock(&pstUi->stMtx);
        return 0; /* 已在推流 */
    }

    pstUi->bPushEnable = 1;
    pthread_cond_signal(&pstUi->stCond);
    pthread_mutex_unlock(&pstUi->stMtx);

    SC_LOG_I("push stream to UI start");
    return 0;
}

void sysctrl_ui_stop_pushstream(void)
{
    SYSCTRL_PUSH_UI_S *pstUi = &s_stCtrl.stPushUi;

    pthread_mutex_lock(&pstUi->stMtx);
    if (!pstUi->bPushEnable)
    {
        pthread_mutex_unlock(&pstUi->stMtx);
        return;
    }

    pstUi->bPushEnable = 0;
    pthread_cond_signal(&pstUi->stCond); /* 线程回到待命，不销毁，可再次 start */
    pthread_mutex_unlock(&pstUi->stMtx);

    SC_LOG_I("push stream to UI stop");
}
