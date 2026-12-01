/**
 * @file xrs_lcd.c
 * @brief xrssdk LCD 模块实现
 *
 * 封装基线 LCD 接口（Lcd_*）：
 *   - 初始化  -> Lcd_Open + Lcd_Start（由 Xrs_Sdk_Init 统一调度，失败逆序回滚）
 *   - 送显    -> Lcd_SendFrame（UI 合成整帧 RGB565 后的唯一送显入口）
 *   - 反初始化 -> Lcd_Stop + Lcd_Close（由 Xrs_Sdk_DeInit 统一调度）
 *
 * 基线 Lcd_* 返回 <0 表示失败，本模块统一转成 XRS_ERR_* 错误码，
 * 不把基线错误值直接泄漏给上层。
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_lcd.h"
#include "xrs_log.h"

#include "lcd.h"
#include "xrsdef.h"

/*! LCD 通道号（单屏） */
#define XRS_LCD_CHN (0)

/*! 屏幕分辨率（240x320 RGB565 竖屏） */
#define XRS_LCD_WIDTH (240)
#define XRS_LCD_HEIGHT (320)

/*! 送显线程优先级（基线 Lcd_Start 的线程调度参数） */
#define XRS_LCD_TASK_PRIO (60)

/*! LCD 模块内部状态（仅初始化标记，送显直通基线不缓存） */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
} XRS_LCD_S;

static XRS_LCD_S g_stLcd = {.mtx = PTHREAD_MUTEX_INITIALIZER, .bInited = 0};

/*!
*  @brief LCD 模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体（LCD 参数固定，当前未用）
*  @return XRS_OK 成功；重复初始化视为成功
*/
XRS_INTERNAL int32_t Xrs_LCD_Init(const void *pstConfig)
{
    (void)pstConfig;
    SINT32 s32Ret;

    pthread_mutex_lock(&g_stLcd.mtx);
    if (g_stLcd.bInited)
    {
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_OK;
    }

    LCD_CONF_S stConf = {.Width = XRS_LCD_WIDTH, .Height = XRS_LCD_HEIGHT};

    s32Ret = Lcd_Open(XRS_LCD_CHN, stConf);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Lcd_Open failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_IO;
    }

    s32Ret = Lcd_Start(XRS_LCD_CHN, XRS_LCD_TASK_PRIO);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Lcd_Start failed(%#x)", s32Ret);
        Lcd_Close(XRS_LCD_CHN);
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_IO;
    }

    g_stLcd.bInited = 1;
    pthread_mutex_unlock(&g_stLcd.mtx);

    XRS_LOG_I("lcd init ok (%dx%d)", XRS_LCD_WIDTH, XRS_LCD_HEIGHT);
    return XRS_OK;
}

/*!
*  @brief LCD 模块反初始化（由 Xrs_Sdk_DeInit 调用）
*  @return XRS_OK 成功；未初始化视为成功
*/
XRS_INTERNAL int32_t Xrs_LCD_DeInit(void)
{
    SINT32 s32Ret;

    pthread_mutex_lock(&g_stLcd.mtx);
    if (!g_stLcd.bInited)
    {
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_OK;
    }

    s32Ret = Lcd_Stop(XRS_LCD_CHN);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Lcd_Stop failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_IO;
    }

    s32Ret = Lcd_Close(XRS_LCD_CHN);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Lcd_Close failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_IO;
    }

    g_stLcd.bInited = 0;
    pthread_mutex_unlock(&g_stLcd.mtx);

    XRS_LOG_I("lcd deinit ok");
    return XRS_OK;
}

/**
 * @brief 送显一帧图像（UI 合成整帧后的唯一送显入口）
 * @param pData 帧数据指针（RGB565 整帧）
 * @param u32DataSize 帧数据大小（字节）
 * @return XRS_OK 成功；XRS_ERR_PARAM 空指针/大小为 0；XRS_ERR_NOT_INIT 未初始化；XRS_ERR_IO 送显失败
 */
int32_t Xrs_Lcd_RefreshFrame(uint8_t *pData, uint32_t u32DataSize)
{
    if ((NULL == pData) || (0 == u32DataSize))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stLcd.mtx);
    if (!g_stLcd.bInited)
    {
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_NOT_INIT;
    }

    SINT32 s32Ret = Lcd_SendFrame(XRS_LCD_CHN, (UINT8 *)pData, u32DataSize);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Lcd_SendFrame failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stLcd.mtx);
        return XRS_ERR_IO;
    }
    pthread_mutex_unlock(&g_stLcd.mtx);

    return XRS_OK;
}
