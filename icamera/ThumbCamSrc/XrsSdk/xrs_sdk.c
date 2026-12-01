/**
 * @file xrs_sdk.c
 * @brief xrssdk 对外总入口实现
 *
 * 初始化顺序（失败时严格逆序回滚，不留半初始化状态）：
 *   配置 -> 码流组帧 -> 板级硬件(halmod) -> 业务模块 -> (媒体通路按需建立)
 *
 * 说明：VI/VPSS/VENC 通路不在 Init 时建立，而是由 video 在首次
 * StartEncode/StartSubStream 时按当前参数建立，避免开机即占用编码资源。
 *
 * 反初始化顺序与初始化相反：
 *   业务模块 -> 板级硬件 -> 码流组帧
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_sdk.h"
#include "xrs_lcd.h"
#include "xrs_video.h"
#include "xrs_audio.h"
#include "xrs_osd.h"
#include "xrs_isp.h"
#include "xrs_snapshot.h"
#include "xrs_config.h"
#include "xrs_stream.h"
#include "xrs_halmod.h"
#include "xrs_log.h"

/*! 各业务模块的内部初始化/反初始化接口（模块内部使用，不导出） */
XRS_INTERNAL int32_t Xrs_Video_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_Video_DeInit(void);
XRS_INTERNAL int32_t Xrs_Audio_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_Audio_DeInit(void);
XRS_INTERNAL int32_t Xrs_Osd_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_Osd_DeInit(void);
XRS_INTERNAL int32_t Xrs_ISP_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_ISP_DeInit(void);
XRS_INTERNAL int32_t Xrs_Snapshot_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_Snapshot_DeInit(void);
XRS_INTERNAL int32_t Xrs_LCD_Init(const void *pstConfig);
XRS_INTERNAL int32_t Xrs_LCD_DeInit(void);

/*! 模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t bConfigLoaded;
    int32_t bStreamInit;
    int32_t bVideoInit;
    int32_t bAudioInit;
    int32_t bOsdInit;
    int32_t bIspInit;
    int32_t bSnapshotInit;
    int32_t bLcdInit;
    int32_t bHalInit;
    XRS_CONFIG_S stConfig;
} XRS_SDK_S;

static XRS_SDK_S g_stSdk = {PTHREAD_MUTEX_INITIALIZER,
                            0,
                            0,
                            0,
                            0,
                            0,
                            0,
                            0,
                            0,
                            0,
                            0,
                            {
                                {0, 0, 0, 0, 0, 0, 0, 0}, /* video */
                                {0, 0, 0},                /* audio */
                                {0},                      /* snapshot */
                                {0, 0, {0}}               /* osd */
                            }};

int32_t Xrs_Sdk_Init(void)
{
    pthread_mutex_lock(&g_stSdk.mtx);
    if (g_stSdk.bInited)
    {
        pthread_mutex_unlock(&g_stSdk.mtx);
        return XRS_ERR_ALREADY_INIT;
    }

    /* ---------- 1. 配置 ---------- */
    if (XRS_OK != Xrs_Config_Load(&g_stSdk.stConfig))
    {
        goto err_ret;
    }
    g_stSdk.bConfigLoaded = 1;

    /* ---------- 2. 码流组帧 ---------- */
    if (XRS_OK != Xrs_Stream_Init())
    {
        goto err_config;
    }
    g_stSdk.bStreamInit = 1;

    /* ---------- 3. 板级硬件（IR-Cut/LED/温度/看门狗） ---------- */
    if (XRS_OK != Xrs_HalMod_Init())
    {
        goto err_stream;
    }
    g_stSdk.bHalInit = 1;

    /* ---------- 4. 业务模块 ---------- */
    if (XRS_OK != Xrs_Video_Init(&g_stSdk.stConfig))
    {
        goto err_hal;
    }
    g_stSdk.bVideoInit = 1;

    if (XRS_OK != Xrs_Audio_Init(&g_stSdk.stConfig))
    {
        goto err_video;
    }
    g_stSdk.bAudioInit = 1;

    if (XRS_OK != Xrs_Osd_Init(&g_stSdk.stConfig))
    {
        goto err_audio;
    }
    g_stSdk.bOsdInit = 1;

    if (XRS_OK != Xrs_ISP_Init(&g_stSdk.stConfig))
    {
        goto err_osd;
    }
    g_stSdk.bIspInit = 1;

    if (XRS_OK != Xrs_Snapshot_Init(&g_stSdk.stConfig))
    {
        goto err_isp;
    }
    g_stSdk.bSnapshotInit = 1;

    if (XRS_OK != Xrs_LCD_Init(&g_stSdk.stConfig))
    {
        goto err_snapshot;
    }
    g_stSdk.bLcdInit = 1;

    g_stSdk.bInited = 1;
    pthread_mutex_unlock(&g_stSdk.mtx);

    XRS_LOG_I("xrssdk init ok");
    return XRS_OK;

    /* ---------- 逆序回滚 ---------- */
err_snapshot:
    Xrs_Snapshot_DeInit();
    g_stSdk.bSnapshotInit = 0;
err_isp:
    Xrs_ISP_DeInit();
    g_stSdk.bIspInit = 0;
err_osd:
    Xrs_Osd_DeInit();
    g_stSdk.bOsdInit = 0;
err_audio:
    Xrs_Audio_DeInit();
    g_stSdk.bAudioInit = 0;
err_video:
    Xrs_Video_DeInit();
    g_stSdk.bVideoInit = 0;
err_hal:
    Xrs_HalMod_DeInit();
    g_stSdk.bHalInit = 0;
err_stream:
    Xrs_Stream_DeInit();
    g_stSdk.bStreamInit = 0;
err_config:
    g_stSdk.bConfigLoaded = 0;
err_ret:
    pthread_mutex_unlock(&g_stSdk.mtx);
    XRS_LOG_E("xrssdk init failed, rolled back");
    return XRS_ERR_INTERNAL;
}

int32_t Xrs_Sdk_DeInit(void)
{
    pthread_mutex_lock(&g_stSdk.mtx);
    if (!g_stSdk.bInited)
    {
        pthread_mutex_unlock(&g_stSdk.mtx);
        return XRS_OK;
    }

    /* 逆序释放：显示 -> 业务模块 -> 板级硬件 -> 码流组帧 */
    Xrs_LCD_DeInit();
    g_stSdk.bLcdInit = 0;

    Xrs_Snapshot_DeInit();
    g_stSdk.bSnapshotInit = 0;

    Xrs_ISP_DeInit();
    g_stSdk.bIspInit = 0;

    Xrs_Osd_DeInit();
    g_stSdk.bOsdInit = 0;

    Xrs_Audio_DeInit();
    g_stSdk.bAudioInit = 0;

    /* Video_DeInit 内部会停子码流线程、停编码、关闭 VI/VPSS/VENC 通路 */
    Xrs_Video_DeInit();
    g_stSdk.bVideoInit = 0;

    if (g_stSdk.bHalInit)
    {
        Xrs_HalMod_DeInit();
        g_stSdk.bHalInit = 0;
    }

    if (g_stSdk.bStreamInit)
    {
        Xrs_Stream_DeInit();
        g_stSdk.bStreamInit = 0;
    }

    g_stSdk.bConfigLoaded = 0;
    g_stSdk.bInited = 0;
    pthread_mutex_unlock(&g_stSdk.mtx);

    XRS_LOG_I("xrssdk deinit ok");
    return XRS_OK;
}

int32_t Xrs_Sdk_IsInited(void)
{
    return g_stSdk.bInited;
}
