/**
    * @file xrs_audio.c
    * @brief xrssdk 音频模块实现
    *
    * 本模块直接调用基线 AI / AENC 接口，不经由任何中间转发层。
    * 采集链路：AI(采样) -> 绑定 -> AENC(AAC/G711 编码) -> 回调 -> 组帧 -> 交给消费方
    *
    * 参数（编码格式/采样率/音量）在启动时下发给基线；音量支持运行时热更新。
    */
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include "xrs_audio.h"
#include "xrs_config.h"
#include "xrs_stream.h"
#include "xrs_log.h"

#include "ai.h"
#include "aenc.h"
#include "acomm.h"
#include "vcomm.h"

/*! AI 采集通道号 */
#define XRS_AI_CHN (0)

/*! AENC 编码通道号 */
#define XRS_AENC_CHN (0)

/*! AENC 模块最大通道数 */
#define XRS_AENC_MAX_CHN (1)

/*! 音频每帧采样点数：G711 8KHz 下 320 点 = 40ms */
#define XRS_AUDIO_SAMPLES_PER_FRM (320)
/*! AAC 每帧采样点数（AACLC 固定 1024 点，8KHz 下 128ms/帧） */
#define XRS_AUDIO_AAC_SAMPLES_PER_FRM (1024)

/*! 音频帧缓存数量 */
#define XRS_AUDIO_CACHE_NUM (3)

/*! 默认音量（0~100） */
#define XRS_AUDIO_VOLUME_DEF (80)

/*! 默认采样率 */
#define XRS_AUDIO_RATE_DEF (8000)

/*! 音量上限 */
#define XRS_AUDIO_VOLUME_MAX (100)

/*! 音频模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t bRunning;
    int32_t s32Codec; /* XRS_AUDIO_CODEC_E */
    uint32_t u32SampleRate;
    int32_t s32Volume;
    int32_t bAiOpened;
    int32_t bAencOpened;
    int32_t bAencChnOpened;
} XRS_AUDIO_S;

static XRS_AUDIO_S g_stAudio = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                                .bInited = 0,
                                .bRunning = 0,
                                .s32Codec = XRS_AUDIO_CODEC_G711U,
                                .u32SampleRate = XRS_AUDIO_RATE_DEF,
                                .s32Volume = XRS_AUDIO_VOLUME_DEF,
                                .bAiOpened = 0,
                                .bAencOpened = 0,
                                .bAencChnOpened = 0};

/*!
    *  @brief 音频编码数据回调（由基线 AENC 线程调用）
    *  @param data 真实音频码流数据（AAC/G711，不含基线帧头）
    *  @param size 数据长度
    *  @return 0
    */
static SINT32 AudioDataCallback(SINT32 stype, SINT32 idx, SINT8 *pHead, SINT32 Headsize, SINT8 *data, SINT32 size)
{
    if ((NULL == data) || (size <= 0))
    {
        return 0;
    }

    if (access("/mnt/mtd/testastream", F_OK) == 0)
    {
        XRS_LOG_I("stype: %d, idx: %d, pHead: %p, Headsize: %d, data: %p, size: %d\n", stype, idx, pHead, Headsize,
                  data, size);
    }

    MSSTD_S *pstMsstd = (MSSTD_S *)pHead;
    uint32_t u32Sec = pstMsstd->TimeSec;
    uint32_t u32Usec = pstMsstd->TimeMSec * 1000;

    Xrs_Stream_PushAudio((const uint8_t *)data, size, u32Sec, u32Usec);
    return 0;
}

/*!
    *  @brief XRS 音频格式转基线编码类型
    *  @param s32Codec XRS_AUDIO_CODEC_E
    *  @return 基线 AUDIO_TYPE_E
    */
static AUDIO_TYPE_E CodecToAudioType(int32_t s32Codec)
{
    switch (s32Codec)
    {
    case XRS_AUDIO_CODEC_G711A:
        return AUDIO_G711A;
    case XRS_AUDIO_CODEC_AAC:
        return AUDIO_AAC;
    case XRS_AUDIO_CODEC_G711U:
    default:
        return AUDIO_G711U;
    }
}

/*!
    *  @brief 编码格式转每帧采样点数
    *  @param s32Codec XRS_AUDIO_CODEC_E
    *  @return 基线 Aenc_Chn_Open 的 u32NumPerFrm
    *  @note  AACLC 帧长固定 1024 点，G711 用 40ms 帧（8KHz 下 320 点）
    */
static uint32_t CodecToSamplesPerFrm(int32_t s32Codec)
{
    return (XRS_AUDIO_CODEC_AAC == s32Codec) ? XRS_AUDIO_AAC_SAMPLES_PER_FRM : XRS_AUDIO_SAMPLES_PER_FRM;
}

/*!
    *  @brief 采样率转基线枚举
    *  @param u32Rate 采样率
    *  @return 基线 AUDIO_SAMPLE_RATE_E
    */
static AUDIO_SAMPLE_RATE_E RateToEnum(uint32_t u32Rate)
{
    switch (u32Rate)
    {
    case 8000:
        return XRS_AUDIO_SAMPLE_RATE_8000;
    case 16000:
        return XRS_AUDIO_SAMPLE_RATE_16000;
    case 44100:
        return XRS_AUDIO_SAMPLE_RATE_44100;
    case 48000:
        return XRS_AUDIO_SAMPLE_RATE_48000;
    default:
        return XRS_AUDIO_SAMPLE_RATE_8000;
    }
}

int32_t Xrs_Audio_SetCodec(XRS_AUDIO_CODEC_E eCodec)
{
    if ((XRS_AUDIO_CODEC_G711U != eCodec) && (XRS_AUDIO_CODEC_G711A != eCodec) && (XRS_AUDIO_CODEC_AAC != eCodec))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stAudio.mtx);
    if (g_stAudio.bRunning)
    {
        /* 编码中改格式需要重建 AENC 通道，由调用方先 Stop */
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_STATE;
    }
    g_stAudio.s32Codec = (int32_t)eCodec;
    pthread_mutex_unlock(&g_stAudio.mtx);

    return XRS_OK;
}

int32_t Xrs_Audio_SetSampleRate(uint32_t u32SampleRate)
{
    if ((8000 != u32SampleRate) && (16000 != u32SampleRate) && (44100 != u32SampleRate) && (48000 != u32SampleRate))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stAudio.mtx);
    if (g_stAudio.bRunning)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_STATE;
    }
    g_stAudio.u32SampleRate = u32SampleRate;
    pthread_mutex_unlock(&g_stAudio.mtx);

    return XRS_OK;
}

int32_t Xrs_Audio_Start(void)
{
    pthread_mutex_lock(&g_stAudio.mtx);
    if (!g_stAudio.bInited)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (g_stAudio.bRunning)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_OK;
    }

    /* -------- 1. AI：采集 -------- */
    AI_CONF_S stAiCfg;
    memset(&stAiCfg, 0, sizeof(stAiCfg));
    stAiCfg.MaxLocalChn = 1;
    stAiCfg.MaxTalkChn = 1;

    SINT32 s32Ret = Ai_Open(XRS_AI_CHN, stAiCfg, AUDIO_DEV_CFG_MODE_T);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Ai_Open failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }
    g_stAudio.bAiOpened = 1;

    s32Ret = Ai_Start(0, 0);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Ai_Start failed(%#x)", s32Ret);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }

    /* 采集通道参数：采样率、位宽、每帧点数 —— 这里把 ini 里的采样率真正下发 */
    AUDIO_CONF_S stAiChnConf;
    memset(&stAiChnConf, 0, sizeof(stAiChnConf));
    stAiChnConf.enRate = RateToEnum(g_stAudio.u32SampleRate);
    stAiChnConf.enBiW = XRS_AUDIO_BIT_WIDTH_16;
    stAiChnConf.enNrLevel = AUDIO_NR_LEVEL_BUTT;
    stAiChnConf.u32NumPerFrm = XRS_AUDIO_SAMPLES_PER_FRM;
    stAiChnConf.u32CacheNum = XRS_AUDIO_CACHE_NUM;

    s32Ret = Ai_Chn_Open(0, AI_CHTYPE_TALK, XRS_AI_CHN, stAiChnConf);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Ai_Chn_Open failed(%#x)", s32Ret);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }

    /* 音量真正下发到基线采集设备 */
    s32Ret = Ai_Set_Volume(0, AUDIO_DEV_AI_TALK, XRS_AI_CHN, g_stAudio.s32Volume);
    if (s32Ret < 0)
    {
        XRS_LOG_W("Ai_Set_Volume failed(%#x), keep baseline default", s32Ret);
    }

    /* -------- 2. AENC：编码 -------- */
    s32Ret = Aenc_Open(XRS_AENC_MAX_CHN, AudioDataCallback, NULL);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Aenc_Open failed(%#x)", s32Ret);
        Ai_Chn_Close(0, AI_CHTYPE_TALK, XRS_AI_CHN);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }
    g_stAudio.bAencOpened = 1;

    s32Ret = Aenc_Start(0, 0);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Aenc_Start failed(%#x)", s32Ret);
        Aenc_Close(0);
        g_stAudio.bAencOpened = 0;
        Ai_Chn_Close(0, AI_CHTYPE_TALK, XRS_AI_CHN);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }

    /* 编码类型真正下发到基线（AAC 每帧 1024 点，G711 每帧 320 点） */
    s32Ret =
        Aenc_Chn_Open(0, XRS_AENC_CHN, CodecToAudioType(g_stAudio.s32Codec), CodecToSamplesPerFrm(g_stAudio.s32Codec));
    if (s32Ret < 0)
    {
        XRS_LOG_E("Aenc_Chn_Open failed(%#x)", s32Ret);
        Aenc_Stop(0);
        Aenc_Close(0);
        g_stAudio.bAencOpened = 0;
        Ai_Chn_Close(0, AI_CHTYPE_TALK, XRS_AI_CHN);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }
    g_stAudio.bAencChnOpened = 1;

    /* -------- 3. 绑定 AI -> AENC -------- */
    AENC_BIND_CONF_S stBind;
    memset(&stBind, 0, sizeof(stBind));
    stBind.AencSrcChn = (UINT8)XRS_AI_CHN;
    stBind.SrcDevType = (UINT8)AUDIO_DEV_AI_TALK;
    stBind.AencDstChn = (UINT8)XRS_AENC_CHN;

    s32Ret = Aenc_Chn_Bind(0, stBind);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Aenc_Chn_Bind failed(%#x)", s32Ret);
        Aenc_Chn_Close(0, XRS_AENC_CHN);
        Aenc_Stop(0);
        Aenc_Close(0);
        g_stAudio.bAencChnOpened = 0;
        g_stAudio.bAencOpened = 0;
        Ai_Chn_Close(0, AI_CHTYPE_TALK, XRS_AI_CHN);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_IO;
    }

    /* 帧头负载类型与实际编码格式保持一致 */
    Xrs_Stream_SetAudioCodec(g_stAudio.s32Codec);

    g_stAudio.bRunning = 1;
    pthread_mutex_unlock(&g_stAudio.mtx);

    XRS_LOG_I("audio started: codec=%d rate=%u vol=%d", g_stAudio.s32Codec, g_stAudio.u32SampleRate,
              g_stAudio.s32Volume);
    return XRS_OK;
}

int32_t Xrs_Audio_Stop(void)
{
    pthread_mutex_lock(&g_stAudio.mtx);
    if (!g_stAudio.bInited)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (!g_stAudio.bRunning)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_OK;
    }

    /* 逆序解除：解绑 -> 关编码通道 -> 停编码 -> 停采集 -> 关采集 */
    AENC_BIND_CONF_S stBind;
    memset(&stBind, 0, sizeof(stBind));
    stBind.AencSrcChn = (UINT8)XRS_AI_CHN;
    stBind.SrcDevType = (UINT8)AUDIO_DEV_AI_TALK;
    stBind.AencDstChn = (UINT8)XRS_AENC_CHN;
    Aenc_Chn_UnBind(0, stBind);

    if (g_stAudio.bAencChnOpened)
    {
        Aenc_Chn_Close(0, XRS_AENC_CHN);
        g_stAudio.bAencChnOpened = 0;
    }
    if (g_stAudio.bAencOpened)
    {
        Aenc_Stop(0);
        Aenc_Close(0);
        g_stAudio.bAencOpened = 0;
    }
    if (g_stAudio.bAiOpened)
    {
        Ai_Chn_Close(0, AI_CHTYPE_TALK, XRS_AI_CHN);
        Ai_Stop(0);
        Ai_Close(0);
        g_stAudio.bAiOpened = 0;
    }

    g_stAudio.bRunning = 0;
    pthread_mutex_unlock(&g_stAudio.mtx);

    XRS_LOG_I("audio stopped");
    return XRS_OK;
}

int32_t Xrs_Audio_SetVolume(int32_t s32Volume)
{
    if ((s32Volume < 0) || (s32Volume > XRS_AUDIO_VOLUME_MAX))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stAudio.mtx);
    if (!g_stAudio.bInited)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stAudio.s32Volume = s32Volume;

    /* 运行中立即下发生效；未运行则保存，Start 时统一下发 */
    int32_t s32Ret = XRS_OK;
    if (g_stAudio.bAiOpened)
    {
        SINT32 s32BaseRet = Ai_Set_Volume(0, AUDIO_DEV_AI_TALK, XRS_AI_CHN, s32Volume);
        if (s32BaseRet < 0)
        {
            XRS_LOG_E("Ai_Set_Volume failed(%#x)", s32BaseRet);
            s32Ret = XRS_ERR_IO;
        }
    }
    pthread_mutex_unlock(&g_stAudio.mtx);

    return s32Ret;
}

int32_t Xrs_Audio_GetVolume(int32_t *ps32Volume)
{
    if (NULL == ps32Volume)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stAudio.mtx);
    *ps32Volume = g_stAudio.s32Volume;

    /* 运行中优先返回基线的真实音量，避免与硬件不一致 */
    if (g_stAudio.bAiOpened)
    {
        SINT32 s32BaseVol = 0;
        if (Ai_Get_Volume(0, AUDIO_DEV_AI_TALK, XRS_AI_CHN, &s32BaseVol) >= 0)
        {
            g_stAudio.s32Volume = s32BaseVol;
            *ps32Volume = s32BaseVol;
        }
    }
    pthread_mutex_unlock(&g_stAudio.mtx);

    return XRS_OK;
}

/*!
    *  @brief 音频模块初始化（由 Xrs_Sdk_Init 调用）
    *  @param pstConfig 配置结构体
    *  @return XRS_OK 成功
    */
XRS_INTERNAL int32_t Xrs_Audio_Init(const void *pstConfig)
{
    const XRS_CONFIG_S *pstCfg = (const XRS_CONFIG_S *)pstConfig;

    pthread_mutex_lock(&g_stAudio.mtx);
    if (g_stAudio.bInited)
    {
        pthread_mutex_unlock(&g_stAudio.mtx);
        return XRS_OK;
    }

    if (NULL != pstCfg)
    {
        g_stAudio.s32Codec = pstCfg->stAudio.s32Codec;
        g_stAudio.u32SampleRate = pstCfg->stAudio.u32SampleRate;
        g_stAudio.s32Volume = pstCfg->stAudio.s32Volume;
    }
    g_stAudio.bInited = 1;
    pthread_mutex_unlock(&g_stAudio.mtx);

    /* 初始化后立即启动音频编码 */
    Xrs_Audio_Start();
    return XRS_OK;
}

/*!
    *  @brief 音频模块反初始化（由 Xrs_Sdk_DeInit 调用）
    *  @return XRS_OK 成功
    */
XRS_INTERNAL int32_t Xrs_Audio_DeInit(void)
{
    /* 仍在运行则先完整停止，避免半初始化状态 */
    Xrs_Audio_Stop();

    pthread_mutex_lock(&g_stAudio.mtx);
    g_stAudio.bRunning = 0;
    g_stAudio.bInited = 0;
    pthread_mutex_unlock(&g_stAudio.mtx);

    return XRS_OK;
}
