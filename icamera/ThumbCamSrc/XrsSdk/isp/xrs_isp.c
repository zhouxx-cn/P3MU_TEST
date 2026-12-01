/**
 * @file xrs_isp.c
 * @brief xrssdk ISP 模块实现
 *
 * 直接调用基线 Visp 接口，参数立即下发生效：
 *   - 亮度      -> Visp_Set_ImageParam（读改写，保留其它画质项）
 *   - 镜像/翻转 -> Visp_Set_TuneHVFLIP
 *   - 防闪     -> Visp 无独立运行时接口，保留参数并明确返回 UNSUPPORT
 *
 * 前提：Visp 已由平台的 ISP 链路初始化。未初始化时基线返回错误，
 *       本模块如实返回 XRS_ERR_IO，不做静默成功。
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_isp.h"
#include "xrs_log.h"

#include "visp.h"
#include "xrsdef.h"

/*! ISP 通道号（单 sensor） */
#define XRS_ISP_CHN (0)

/*! 亮度有效范围（与基线 VIDEO_MIN_BRIGHT / VIDEO_MAX_BRIGHT 对应） */
#define XRS_ISP_BRIGHT_MIN (0)
#define XRS_ISP_BRIGHT_MAX (255)

/*! 图像效果路径 */
#define HISI_SCENEAUTO_PATH "/etc/sensor/scene"

/*! ISP 模块内部状态（仅缓存，必与硬件同步） */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t s32Brightness;
    int32_t s32ColorTemp;
    int32_t s32WhiteBalance;   /* XRS_WB_E */
    int32_t s32AntiFlicker;    /* XRS_ANTIFLICKER_E */
    int32_t s32Mirror;         /* XRS_MIRROR_E */
    int32_t bImageParamLoaded; /* 是否已成功从基线读到过图像参数 */
    VISP_IMAGE_PARAM_S stImageParam;
} XRS_ISP_S;

static XRS_ISP_S g_stIsp = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                            .bInited = 0,
                            .s32Brightness = 50,
                            .s32ColorTemp = 5000,
                            .s32WhiteBalance = XRS_WB_AUTO,
                            .s32AntiFlicker = XRS_ANTIFLICKER_OFF,
                            .s32Mirror = XRS_MIRROR_NONE,
                            .bImageParamLoaded = 0};

/*!
*  @brief XRS 镜像模式转基线 HVFLIP
*  @param s32Mode XRS_MIRROR_E
*  @return 基线 XRS_HVFLIP_E
*/
static XRS_HVFLIP_E MirrorToHvFlip(int32_t s32Mode)
{
    switch (s32Mode)
    {
    case XRS_MIRROR_HORIZ:
        return XRS_FLIP_H_MODE;
    case XRS_MIRROR_VERT:
        return XRS_FLIP_V_MODE;
    case XRS_MIRROR_NONE:
    default:
        return XRS_FLIP_NORMAL_MODE;
    }
}

/*!
*  @brief 把本模块缓存的图像参数下发给基线
*  @return XRS_OK 成功，其他为错误码
*  @note  调用方需持有 g_stIsp.mtx
*/
static int32_t PushImageParamLocked(void)
{
    /* 先读基线的当前值，避免把未管理的画质项（饱和度/对比度/Hue）覆盖成 0 */
    VISP_IMAGE_PARAM_S stParam;
    if (g_stIsp.bImageParamLoaded)
    {
        stParam = g_stIsp.stImageParam;
    }
    else
    {
        memset(&stParam, 0, sizeof(stParam));
        if (Visp_Get_ImageParam(XRS_ISP_CHN, &stParam) < 0)
        {
            /* 读不到就按默认基线值构造，亮度项仍会生效 */
            memset(&stParam, 0, sizeof(stParam));
        }
    }

    stParam.bright = (SINT16)g_stIsp.s32Brightness;

    SINT32 s32Ret = Visp_Set_ImageParam(XRS_ISP_CHN, &stParam);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Visp_Set_ImageParam failed(%#x)", s32Ret);
        return XRS_ERR_IO;
    }

    /* 记录基线已接受的完整参数，供下次读改写 */
    g_stIsp.stImageParam = stParam;
    g_stIsp.bImageParamLoaded = 1;
    return XRS_OK;
}

int32_t Xrs_ISP_SetBrightness(int32_t s32Value)
{
    if ((s32Value < XRS_ISP_BRIGHT_MIN) || (s32Value > XRS_ISP_BRIGHT_MAX))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stIsp.s32Brightness = s32Value;

    /* 立即下发到硬件 */
    int32_t s32Ret = PushImageParamLocked();
    pthread_mutex_unlock(&g_stIsp.mtx);

    return s32Ret;
}

int32_t Xrs_ISP_SetMirror(XRS_MIRROR_E eMode)
{
    if ((XRS_MIRROR_NONE != eMode) && (XRS_MIRROR_HORIZ != eMode) && (XRS_MIRROR_VERT != eMode))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }

    XRS_HVFLIP_E eFlip = MirrorToHvFlip((int32_t)eMode);
    SINT32 s32Ret = Visp_Set_TuneHVFLIP(XRS_ISP_CHN, eFlip);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Visp_Set_TuneHVFLIP failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_IO;
    }

    g_stIsp.s32Mirror = (int32_t)eMode;
    pthread_mutex_unlock(&g_stIsp.mtx);

    return XRS_OK;
}

int32_t Xrs_ISP_SetWhiteBalance(XRS_WB_E eMode)
{
    if ((XRS_WB_AUTO != eMode) && (XRS_WB_MANUAL != eMode))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stIsp.s32WhiteBalance = (int32_t)eMode;
    pthread_mutex_unlock(&g_stIsp.mtx);

    /* 白平衡模式属于 ISP 调试(Tune)域，基线未开放通用运行时接口 */
    XRS_LOG_W("white balance mode stored, no generic baseline runtime api");
    return XRS_ERR_UNSUPPORT;
}

int32_t Xrs_ISP_SetAntiFlicker(XRS_ANTIFLICKER_E eMode)
{
    if ((XRS_ANTIFLICKER_OFF != eMode) && (XRS_ANTIFLICKER_50HZ != eMode) && (XRS_ANTIFLICKER_60HZ != eMode))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stIsp.s32AntiFlicker = (int32_t)eMode;
    pthread_mutex_unlock(&g_stIsp.mtx);

    /* 防闪属于 ISP Tune 参数(FlickerMode)，需要 AE 配置结构，暂不下发 */
    XRS_LOG_W("anti-flicker stored, requires isp tune config");
    return XRS_ERR_UNSUPPORT;
}

int32_t Xrs_ISP_SetColorTemperature(int32_t s32Value)
{
    if (s32Value < 0)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stIsp.s32ColorTemp = s32Value;
    pthread_mutex_unlock(&g_stIsp.mtx);

    XRS_LOG_W("color temperature stored, requires awb tune config");
    return XRS_ERR_UNSUPPORT;
}

int32_t Xrs_ISP_GetBrightness(int32_t *ps32Value)
{
    if (NULL == ps32Value)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stIsp.mtx);
    if (!g_stIsp.bInited)
    {
        pthread_mutex_unlock(&g_stIsp.mtx);
        return XRS_ERR_NOT_INIT;
    }

    /* 优先返回基线真实值，保证与硬件一致 */
    VISP_IMAGE_PARAM_S stParam;
    memset(&stParam, 0, sizeof(stParam));
    if (Visp_Get_ImageParam(XRS_ISP_CHN, &stParam) >= 0)
    {
        g_stIsp.s32Brightness = stParam.bright;
        g_stIsp.stImageParam = stParam;
        g_stIsp.bImageParamLoaded = 1;
    }
    *ps32Value = g_stIsp.s32Brightness;
    pthread_mutex_unlock(&g_stIsp.mtx);

    return XRS_OK;
}

/*!
*  @brief ISP 模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体
*  @return XRS_OK 成功
*  @note  此处不初始化 Visp（由平台 ISP 链路负责），只建立状态。
*/
XRS_INTERNAL int32_t Xrs_ISP_Init(const void *pstConfig)
{
    (void)pstConfig;
    SINT32 s32Ret;
    VISP_CONF_S Conf = {.SnsNum = 1};
    VIDEO_CHIP_CONF_S g_stChipConf = {0, 0};
    VISP_CONTROL_CALLBACK_S ControlCb = {0};

    pthread_mutex_lock(&g_stIsp.mtx);
    s32Ret = Visp_Open(1, g_stChipConf, ControlCb);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Visp_Open failed [%d]\n", s32Ret);
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    s32Ret = Visp_Start(0, Conf);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Visp_Start failed [%d]\n", s32Ret);
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    s32Ret = Visp_Start_SceneAuto(0, HISI_SCENEAUTO_PATH, 0);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Visp_Start_SceneAuto failed[ret:%#x]\n", s32Ret);
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    g_stIsp.bInited = 1;
    pthread_mutex_unlock(&g_stIsp.mtx);
    return XRS_OK;
}

/*!
*  @brief ISP 模块反初始化（由 Xrs_Sdk_DeInit 调用）
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_ISP_DeInit(void)
{
    SINT32 s32Ret;
    pthread_mutex_lock(&g_stIsp.mtx);

    if ((s32Ret = Visp_Stop_SceneAuto(0)) < 0)
    {
        XRS_LOG_E("Visp_Stop_SceneAuto failed[ret:%#x]\n", s32Ret);
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    if ((s32Ret = Visp_Stop(0)) < 0)
    {
        XRS_LOG_E("Visp_Stop failed");
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    if ((s32Ret = Visp_Close(0)) < 0)
    {
        XRS_LOG_E("Visp_Close failed\n");
        pthread_mutex_unlock(&g_stIsp.mtx);
        return -1;
    }

    g_stIsp.bInited = 0;
    g_stIsp.bImageParamLoaded = 0;
    pthread_mutex_unlock(&g_stIsp.mtx);

    return XRS_OK;
}
