/**
 * @file xrs_video.c
 * @brief xrssdk 视频模块实现
 *
 * 参数策略在本模块，硬件通路在 media 模块。
 * 所有 setter 都会把参数写进本模块状态，并**立即尝试下发给基线**：
 *   - 未建立通路    ：仅保存，等 StartEncode 时生效
 *   - 已在编码中    ：码率/GOP/帧率走热更新；格式/分辨率重建编码通道
 * 这样 ini 与上层调用改的参数，最终都会落到基线，不会只停在内存里。
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_video.h"
#include "global_macro.h"
#include "xrs_media.h"
#include "xrs_config.h"
#include "xrs_stream.h"
#include "xrs_log.h"

/*! VI 采集源分辨率上限兜底（sensor 未配置时使用主码流尺寸） */
#define XRS_SRC_FPS_DEF (20)

/*! 视频模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t bEncodeRunning;
    int32_t s32Codec;
    uint32_t u32Width;
    uint32_t u32Height;
    uint32_t u32Fps;
    uint32_t u32Kbps;
    uint32_t u32Gop;
    uint32_t u32SubWidth;
    uint32_t u32SubHeight;
} XRS_VIDEO_S;

static XRS_VIDEO_S g_stVideo = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                                .bInited = 0,
                                .bEncodeRunning = 0,
                                .s32Codec = XRS_VIDEO_CODEC_H265,
                                .u32Width = 2304,
                                .u32Height = 1296,
                                .u32Fps = 30,
                                .u32Kbps = 4096,
                                .u32Gop = 50,
                                .u32SubWidth = 240,
                                .u32SubHeight = 320};

/*!
*  @brief 用当前参数组装编码参数
*  @param pstEnc 输出参数
*  @note  调用方需持有 g_stVideo.mtx
*/
static void FillEncParam(XRS_MEDIA_ENC_S *pstEnc)
{
    pstEnc->s32Codec = g_stVideo.s32Codec;
    pstEnc->u32Width = g_stVideo.u32Width;
    pstEnc->u32Height = g_stVideo.u32Height;
    pstEnc->u32Fps = g_stVideo.u32Fps;
    pstEnc->u32Kbps = g_stVideo.u32Kbps;
    pstEnc->u32Gop = g_stVideo.u32Gop;
}

/*!
*  @brief 用当前参数组装媒体通路参数
*  @param pstConf 输出参数
*  @note  调用方需持有 g_stVideo.mtx
*/
static void FillMediaConf(XRS_MEDIA_CONF_S *pstConf)
{
    memset(pstConf, 0, sizeof(*pstConf));
    pstConf->u32MainWidth = g_stVideo.u32Width;
    pstConf->u32MainHeight = g_stVideo.u32Height;
    pstConf->u32SubWidth = g_stVideo.u32SubWidth;
    pstConf->u32SubHeight = g_stVideo.u32SubHeight;
    pstConf->s32Codec = g_stVideo.s32Codec;
    pstConf->u32Kbps = g_stVideo.u32Kbps;
    pstConf->u32Gop = g_stVideo.u32Gop;
}

/*!
*  @brief 把当前参数推给基线（未编码时保存，编码中热更新/重建）
*  @return XRS_OK 成功
*  @note  调用方需持有 g_stVideo.mtx
*/
static int32_t ApplyEncParamLocked(void)
{
    if (!Xrs_Media_IsOpened())
    {
        /* 通路未建立：参数已保存在本模块，StartEncode 时会带下去 */
        return XRS_OK;
    }

    XRS_MEDIA_ENC_S stEnc;
    FillEncParam(&stEnc);
    return Xrs_Media_UpdateMainEncode(&stEnc);
}

int32_t Xrs_Video_StartEncode(void)
{
    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (g_stVideo.bEncodeRunning)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_OK;
    }

    XRS_MEDIA_ENC_S stEnc;
    FillEncParam(&stEnc);
    int32_t s32Ret = Xrs_Media_StartMainEncode(&stEnc);
    if (XRS_OK != s32Ret)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return s32Ret;
    }

    /* 帧头负载类型必须与基线实际编码格式一致 */
    Xrs_Stream_SetVideoCodec(g_stVideo.s32Codec);

    g_stVideo.bEncodeRunning = 1;
    pthread_mutex_unlock(&g_stVideo.mtx);

    XRS_LOG_I("video encode start");
    return XRS_OK;
}

int32_t Xrs_Video_StopEncode(void)
{
    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (!g_stVideo.bEncodeRunning)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_OK;
    }

    int32_t s32Ret = Xrs_Media_StopMainEncode();
    if (XRS_OK != s32Ret)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return s32Ret;
    }

    g_stVideo.bEncodeRunning = 0;
    pthread_mutex_unlock(&g_stVideo.mtx);

    XRS_LOG_I("video encode stop");
    return XRS_OK;
}

int32_t Xrs_Video_SetEncodeCodec(XRS_VIDEO_CODEC_E eCodec)
{
    if ((XRS_VIDEO_CODEC_H264 != eCodec) && (XRS_VIDEO_CODEC_H265 != eCodec))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.s32Codec = (int32_t)eCodec;

    /* 立即下发：编码中会重建编码通道，未编码则只保存 */
    int32_t s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    return s32Ret;
}

/* 分辨率档位表：Edvr.cfg [VIDEO] ResGear 只存档位值，映射在此展开； */
static const struct
{
    uint32_t u32Width;
    uint32_t u32Height;
} s_astGear[] = {
    {2304, 1296}, /* 0: 1296P */
    {1920, 1080}, /* 1: 1920P */
    {1080, 720},  /* 2: 720P */
};
#define XRS_VIDEO_GEAR_NUM (sizeof(s_astGear) / sizeof(s_astGear[0]))

int32_t Xrs_Video_SetResolutionGear(int32_t s32Gear)
{
    int32_t s32Ret;
    if ((s32Gear < 0) || (s32Gear >= (int32_t)XRS_VIDEO_GEAR_NUM))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.u32Width = s_astGear[s32Gear].u32Width;
    g_stVideo.u32Height = s_astGear[s32Gear].u32Height;

    s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    if (s32Ret != XRS_OK)
    {
        XRS_LOG_E("ApplyEncParamLocked failed, ret = %d", s32Ret);
    }
    return s32Ret;
}

int32_t Xrs_Video_GetGearAttr(int32_t s32Gear, uint32_t *pu32Width, uint32_t *pu32Height)
{
    if ((s32Gear < 0) || (s32Gear >= (int32_t)XRS_VIDEO_GEAR_NUM))
    {
        XRS_LOG_E("s32Gear = %d out of range, clamp to 0", s32Gear);
        s32Gear = 0;
    }

    if (pu32Width != NULL)
    {
        *pu32Width = s_astGear[s32Gear].u32Width;
    }
    if (pu32Height != NULL)
    {
        *pu32Height = s_astGear[s32Gear].u32Height;
    }
    return XRS_OK;
}

int32_t Xrs_Video_SetBitrate(uint32_t kbps)
{
    if (0 == kbps)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.u32Kbps = kbps;

    int32_t s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    return s32Ret;
}

int32_t Xrs_Video_SetFrameRate(uint32_t fps)
{
    if (0 == fps)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.u32Fps = fps;

    int32_t s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    return s32Ret;
}

int32_t Xrs_Video_SetGop(uint32_t gop)
{
    if (0 == gop)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.u32Gop = gop;

    int32_t s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    return s32Ret;
}

int32_t Xrs_Video_GetSubStreamSize(uint32_t *pwWidth, uint32_t *phHeight)
{
    if ((NULL == pwWidth) || (NULL == phHeight))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    *pwWidth = g_stVideo.u32SubWidth;
    *phHeight = g_stVideo.u32SubHeight;
    pthread_mutex_unlock(&g_stVideo.mtx);

    return XRS_OK;
}

int32_t Xrs_Video_GetEncParam(XRS_VIDEO_ENC_PARAM_S *pstParam)
{
    if (NULL == pstParam)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    pstParam->s32Codec = g_stVideo.s32Codec;
    pstParam->u32Width = g_stVideo.u32Width;
    pstParam->u32Height = g_stVideo.u32Height;
    pstParam->u32Fps = g_stVideo.u32Fps;
    pstParam->u32Kbps = g_stVideo.u32Kbps;
    pstParam->u32Gop = g_stVideo.u32Gop;
    pthread_mutex_unlock(&g_stVideo.mtx);

    return XRS_OK;
}

/*!
*  @brief 视频模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体
*  @return XRS_OK 成功
*  @note  此处按当前参数建立 VI/VPSS 通路；VENC 编码通道在首次 StartEncode 建立。
*/
XRS_INTERNAL int32_t Xrs_Video_Init(const void *pstConfig)
{
    const XRS_CONFIG_S *pstCfg = (const XRS_CONFIG_S *)pstConfig;

    pthread_mutex_lock(&g_stVideo.mtx);
    if (g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_OK;
    }

    if (NULL != pstCfg)
    {
        g_stVideo.s32Codec = pstCfg->stVideo.s32MainCodec;
        g_stVideo.u32Width = pstCfg->stVideo.u32MainWidth;
        g_stVideo.u32Height = pstCfg->stVideo.u32MainHeight;
        g_stVideo.u32Fps = pstCfg->stVideo.u32MainFps;
        g_stVideo.u32Kbps = pstCfg->stVideo.u32MainBitRate;
        g_stVideo.u32Gop = pstCfg->stVideo.u32MainGop;
        g_stVideo.u32SubWidth = pstCfg->stVideo.u32SubWidth;
        g_stVideo.u32SubHeight = pstCfg->stVideo.u32SubHeight;
    }

    /* 首次编码：按当前参数建立 VI/VPSS/VENC 通路 */
    if (!Xrs_Media_IsOpened())
    {
        XRS_MEDIA_CONF_S stConf;
        FillMediaConf(&stConf);
        int32_t s32Ret = Xrs_Media_Open(&stConf);
        if (XRS_OK != s32Ret)
        {
            pthread_mutex_unlock(&g_stVideo.mtx);
            XRS_LOG_E("media open failed(%d)", s32Ret);
            return s32Ret;
        }
    }

    g_stVideo.bInited = 1;
    pthread_mutex_unlock(&g_stVideo.mtx);

    return XRS_OK;
}

/*!
*  @brief 视频模块反初始化（由 Xrs_Sdk_DeInit 调用）
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_Video_DeInit(void)
{
    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_OK;
    }
    pthread_mutex_unlock(&g_stVideo.mtx);

    /* 停编码，最后关通路 */
    Xrs_Video_StopEncode();
    Xrs_Media_Close();

    pthread_mutex_lock(&g_stVideo.mtx);
    g_stVideo.bEncodeRunning = 0;
    g_stVideo.bInited = 0;
    pthread_mutex_unlock(&g_stVideo.mtx);

    return XRS_OK;
}
