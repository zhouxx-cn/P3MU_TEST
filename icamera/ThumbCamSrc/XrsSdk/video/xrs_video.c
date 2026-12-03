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
#include <time.h>

#include "xrs_video.h"
#include "global_macro.h"
#include "xrs_media.h"
#include "xrs_config.h"
#include "xrs_stream.h"
#include "xrs_log.h"

/*! 子码流取帧线程：单次取帧阻塞超时（毫秒），决定线程响应停止的最长延迟 */
#define XRS_SUB_PULL_TIMEOUT_MS (100)

/*! VI 采集源分辨率上限兜底（sensor 未配置时使用主码流尺寸） */
#define XRS_SRC_FPS_DEF (20)

/*! 视频模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t bEncodeRunning;
    int32_t bSubStreamRunning;
    int32_t s32Codec;
    uint32_t u32Width;
    uint32_t u32Height;
    uint32_t u32Fps;
    uint32_t u32Kbps;
    uint32_t u32Gop;
    uint32_t u32SubWidth;
    uint32_t u32SubHeight;

    /* 子码流取帧线程 */
    pthread_t stSubThread;
    int32_t bSubThreadValid;
    int32_t bSubThreadStop;
    Xrs_VideoFrameCallback pfnSubCb;
    void *pSubUser;
} XRS_VIDEO_S;

static XRS_VIDEO_S g_stVideo = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                                .bInited = 0,
                                .bEncodeRunning = 0,
                                .bSubStreamRunning = 0,
                                .s32Codec = XRS_VIDEO_CODEC_H265,
                                .u32Width = 2304,
                                .u32Height = 1296,
                                .u32Fps = 30,
                                .u32Kbps = 4096,
                                .u32Gop = 50,
                                .u32SubWidth = 240,
                                .u32SubHeight = 320,
                                .bSubThreadValid = 0,
                                .bSubThreadStop = 0,
                                .pfnSubCb = NULL,
                                .pSubUser = NULL};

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

/*!
*  @brief 子码流取帧线程
*  @param pArg 线程参数（未使用）
*  @return NULL
*  @note  VPSS 无回调接口，只能拉模式 + 自建线程；
*         每帧 Get 成功后必须 Release 配对。
*/
static void *SubStreamThread(void *pArg)
{
    UNUSED(pArg);
    PRT_TID_NAME("XrsSdk_SubStreamThread");

    for (;;)
    {
        pthread_mutex_lock(&g_stVideo.mtx);
        int32_t bStop = g_stVideo.bSubThreadStop;
        int32_t bRunning = g_stVideo.bSubStreamRunning;
        Xrs_VideoFrameCallback pfnCb = g_stVideo.pfnSubCb;
        void *pUser = g_stVideo.pSubUser;
        pthread_mutex_unlock(&g_stVideo.mtx);

        if (bStop || !bRunning || (NULL == pfnCb))
        {
            break;
        }

        uint8_t *pData = NULL;
        uint32_t u32Len = 0;
        uint32_t u32W = 0;
        uint32_t u32H = 0;
        int32_t s32Ret = Xrs_Media_GetSubFrame(&pData, &u32Len, &u32W, &u32H, XRS_SUB_PULL_TIMEOUT_MS);
        if (XRS_OK == s32Ret)
        {
            /* 回调在持锁外触发：避免 UI 回调内反向调用视频接口造成死锁 */
            pfnCb(pData, u32Len, u32W, u32H, pUser);
            Xrs_Media_ReleaseSubFrame();
        }
        else if ((XRS_ERR_TIMEOUT != s32Ret) && (XRS_ERR_NOT_INIT != s32Ret) && (XRS_ERR_STATE != s32Ret))
        {
            /* 取帧异常时短暂退避，避免线程空转占满 CPU */
            struct timespec stDelay;
            stDelay.tv_sec = 0;
            stDelay.tv_nsec = 10 * 1000 * 1000;
            nanosleep(&stDelay, NULL);
        }
    }

    return NULL;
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

int32_t Xrs_Video_SetResolution(uint32_t wWidth, uint32_t hHeight)
{
    if ((0 == wWidth) || (0 == hHeight))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stVideo.u32Width = wWidth;
    g_stVideo.u32Height = hHeight;

    int32_t s32Ret = ApplyEncParamLocked();
    pthread_mutex_unlock(&g_stVideo.mtx);

    return s32Ret;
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

int32_t Xrs_Video_StartSubStream(Xrs_VideoFrameCallback pfnCb, void *pUser)
{
    if (NULL == pfnCb)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (g_stVideo.bSubStreamRunning)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_OK;
    }

    g_stVideo.pfnSubCb = pfnCb;
    g_stVideo.pSubUser = pUser;
    g_stVideo.bSubThreadStop = 0;
    g_stVideo.bSubStreamRunning = 1;

    if (0 != pthread_create(&g_stVideo.stSubThread, NULL, SubStreamThread, NULL))
    {
        g_stVideo.bSubStreamRunning = 0;
        g_stVideo.pfnSubCb = NULL;
        g_stVideo.pSubUser = NULL;
        pthread_mutex_unlock(&g_stVideo.mtx);
        XRS_LOG_E("create sub stream thread failed");
        return XRS_ERR_INTERNAL;
    }
    g_stVideo.bSubThreadValid = 1;
    pthread_mutex_unlock(&g_stVideo.mtx);

    XRS_LOG_I("sub stream start");
    return XRS_OK;
}

int32_t Xrs_Video_StopSubStream(void)
{
    pthread_t stThread;
    int32_t bNeedJoin = 0;

    pthread_mutex_lock(&g_stVideo.mtx);
    if (!g_stVideo.bInited)
    {
        pthread_mutex_unlock(&g_stVideo.mtx);
        return XRS_ERR_NOT_INIT;
    }

    if (g_stVideo.bSubThreadValid)
    {
        /* 先置停止标志，再在锁外 join，避免线程无法取锁而死锁 */
        g_stVideo.bSubThreadStop = 1;
        g_stVideo.bSubStreamRunning = 0;
        stThread = g_stVideo.stSubThread;
        bNeedJoin = 1;
        g_stVideo.bSubThreadValid = 0;
    }
    pthread_mutex_unlock(&g_stVideo.mtx);

    if (bNeedJoin && !pthread_equal(pthread_self(), stThread))
    {
        pthread_join(stThread, NULL);
    }
    else if (bNeedJoin)
    {
        /* 在回调线程内调用 Stop：不能 join 自己，置停止标志后线程自然退出 */
        pthread_detach(stThread);
    }

    pthread_mutex_lock(&g_stVideo.mtx);
    g_stVideo.pfnSubCb = NULL;
    g_stVideo.pSubUser = NULL;
    g_stVideo.bSubThreadStop = 0;
    pthread_mutex_unlock(&g_stVideo.mtx);

    XRS_LOG_I("sub stream stop");
    return XRS_OK;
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

/*!
*  @brief 视频模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体
*  @return XRS_OK 成功
*  @note  此处只读取参数，不建立硬件通路；通路在首次 StartEncode/StartSubStream 建立。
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

    /* 先回收子码流线程，再停编码，最后关通路 */
    Xrs_Video_StopSubStream();
    Xrs_Video_StopEncode();
    Xrs_Media_Close();

    pthread_mutex_lock(&g_stVideo.mtx);
    g_stVideo.bEncodeRunning = 0;
    g_stVideo.bSubStreamRunning = 0;
    g_stVideo.bInited = 0;
    pthread_mutex_unlock(&g_stVideo.mtx);

    return XRS_OK;
}
