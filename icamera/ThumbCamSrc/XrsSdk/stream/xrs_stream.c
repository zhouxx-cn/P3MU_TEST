/**
 * @file xrs_stream.c
 * @brief xrssdk 码流组帧模块实现
 *
 * 本模块只负责：加帧头 -> 校验长度 -> 交给上层注册的帧输出回调。
 * 不依赖 CircleQueue，也不持有队列句柄；谁消费码流谁注册回调。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>

#include "xrs_stream.h"
#include "xrs_log.h"

/*! 帧头起始码，录像模块据此校验 */
#define XRS_FRAME_START_CODE (0xB7010000U)

/*! 负载类型：负载格式标识 */
#define XRS_LOAD_TYPE_H264 (0x00)
#define XRS_LOAD_TYPE_H265 (0x04)
#define XRS_LOAD_TYPE_G711A (0x01)
#define XRS_LOAD_TYPE_G711U (0x02)

/*! ShowTime 时间基准：90KHz */
#define XRS_SHOWTIME_FREQ (90000U)

/*! 帧头长度校验：必须与 modules/REC 的 H264DATAPACKETHEADER 一致 */
typedef char xrs_frame_head_size_check[(sizeof(XRS_FRAME_HEAD_S) == 28) ? 1 : -1];

/*! 视频帧组帧静态缓冲：主码流单帧（含 IDR）远小于该值，超限则丢弃该帧 */
#define XRS_STREAM_VIDEO_BUF_SIZE (2 * 1024 * 1024)

/*! 音频帧组帧静态缓冲：G711U 单帧仅数百字节 */
#define XRS_STREAM_AUDIO_BUF_SIZE (8 * 1024)

/*!
*  @brief 组帧静态缓冲
*  @note  视频与音频回调来自基线不同线程，各自独占一块缓冲，互不干扰；
*         全程不 malloc/free，杜绝泄漏与长期运行堆碎片。
*/
typedef struct
{
    uint8_t abVideoBuf[XRS_STREAM_VIDEO_BUF_SIZE];
    uint8_t abAudioBuf[XRS_STREAM_AUDIO_BUF_SIZE];
} XRS_STREAM_BUF_S;

/*! 码流模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;        /* 保护计数器、格式、回调与组帧缓冲 */
    int32_t bInited;            /* 是否已初始化 */
    uint32_t u32VideoNo;        /* 视频帧序号 */
    uint32_t u32AudioNo;        /* 音频帧序号 */
    int64_t s64LastVideoUs;     /* 上一视频帧的绝对时间戳（微秒），用于算 ShowTime */
    int64_t s64LastAudioUs;     /* 上一音频帧的绝对时间戳（微秒） */
    int32_t s32VideoCodec;      /* 当前视频负载类型 */
    int32_t s32AudioCodec;      /* 当前音频负载类型 */
    XRS_STREAM_SINK_CB pfnSink; /* 帧输出回调（消费方注册） */
    void *pSinkUser;            /* 回调上下文 */
    XRS_STREAM_BUF_S stBuf;     /* 组帧静态缓冲 */
} XRS_STREAM_S;

static XRS_STREAM_S g_stStream = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                                  .bInited = 0,
                                  .u32VideoNo = 0,
                                  .u32AudioNo = 0,
                                  .s64LastVideoUs = 0,
                                  .s64LastAudioUs = 0,
                                  .s32VideoCodec = XRS_VIDEO_CODEC_H265,
                                  .s32AudioCodec = XRS_AUDIO_CODEC_G711U,
                                  .pfnSink = NULL,
                                  .pSinkUser = NULL};

/*!
*  @brief 视频编码格式转负载类型
*  @param s32Codec XRS_VIDEO_CODEC_E
*  @return 负载类型值
*/
static uint8_t VideoCodecToLoadType(int32_t s32Codec)
{
    return (XRS_VIDEO_CODEC_H264 == s32Codec) ? XRS_LOAD_TYPE_H264 : XRS_LOAD_TYPE_H265;
}

/*!
*  @brief 音频编码格式转负载类型
*  @param s32Codec XRS_AUDIO_CODEC_E
*  @return 负载类型值
*/
static uint8_t AudioCodecToLoadType(int32_t s32Codec)
{
    switch (s32Codec)
    {
    case XRS_AUDIO_CODEC_G711A:
        return XRS_LOAD_TYPE_G711A;
    case XRS_AUDIO_CODEC_AAC:
        return XRS_LOAD_TYPE_H264; /* AAC 暂未定义独立标识，沿用未使用值 */
    case XRS_AUDIO_CODEC_G711U:
    default:
        return XRS_LOAD_TYPE_G711U;
    }
}

/*!
*  @brief 计算 ShowTime（相对上一帧的时间偏差，90KHz）
*  @param s64CurUs    当前帧绝对时间戳（微秒）
*  @param ps64LastUs  上一帧绝对时间戳（微秒），函数内更新
*  @return ShowTime 值
*  @note  用 64 位微秒做差，跨秒/长间隔都不会算错；末位或 1 与 zwsdk 构造方式一致
*/
static uint32_t CalcShowTime(int64_t s64CurUs, int64_t *ps64LastUs)
{
    int64_t s64Delta = s64CurUs - *ps64LastUs;
    if (s64Delta < 0)
    {
        /* 时间回退（对时等）时按最小间隔处理，避免出现巨大跳变 */
        s64Delta = 0;
    }
    *ps64LastUs = s64CurUs;

    /* 微秒 -> 90KHz 计数，再末位或 1 */
    uint32_t u32Ticks = (uint32_t)((s64Delta * XRS_SHOWTIME_FREQ) / 1000000LL);
    u32Ticks |= 1U;
    return u32Ticks;
}

int32_t Xrs_Stream_Init(void)
{
    pthread_mutex_lock(&g_stStream.mtx);
    if (g_stStream.bInited)
    {
        pthread_mutex_unlock(&g_stStream.mtx);
        return XRS_OK;
    }

    g_stStream.u32VideoNo = 0;
    g_stStream.u32AudioNo = 0;
    g_stStream.s64LastVideoUs = 0;
    g_stStream.s64LastAudioUs = 0;
    g_stStream.bInited = 1;
    pthread_mutex_unlock(&g_stStream.mtx);

    XRS_LOG_I("stream module init ok");
    return XRS_OK;
}

int32_t Xrs_Stream_DeInit(void)
{
    pthread_mutex_lock(&g_stStream.mtx);
    if (!g_stStream.bInited)
    {
        pthread_mutex_unlock(&g_stStream.mtx);
        return XRS_OK;
    }
    g_stStream.bInited = 0;
    /* 注销消费方回调，避免反初始化后仍被基线回调触达 */
    g_stStream.pfnSink = NULL;
    g_stStream.pSinkUser = NULL;
    pthread_mutex_unlock(&g_stStream.mtx);

    XRS_LOG_I("stream module deinit ok");
    return XRS_OK;
}

int32_t Xrs_Stream_RegisterSink(XRS_STREAM_SINK_CB pfnSink, void *pUser)
{
    pthread_mutex_lock(&g_stStream.mtx);
    g_stStream.pfnSink = pfnSink;
    g_stStream.pSinkUser = pUser;
    pthread_mutex_unlock(&g_stStream.mtx);

    XRS_LOG_I("stream sink %s", (NULL != pfnSink) ? "registered" : "cleared");
    return XRS_OK;
}

int32_t Xrs_Stream_Reset(void)
{
    pthread_mutex_lock(&g_stStream.mtx);
    g_stStream.u32VideoNo = 0;
    g_stStream.u32AudioNo = 0;
    g_stStream.s64LastVideoUs = 0;
    g_stStream.s64LastAudioUs = 0;
    pthread_mutex_unlock(&g_stStream.mtx);

    return XRS_OK;
}

int32_t Xrs_Stream_SetVideoCodec(int32_t s32Codec)
{
    pthread_mutex_lock(&g_stStream.mtx);
    g_stStream.s32VideoCodec = s32Codec;
    pthread_mutex_unlock(&g_stStream.mtx);
    return XRS_OK;
}

int32_t Xrs_Stream_SetAudioCodec(int32_t s32Codec)
{
    pthread_mutex_lock(&g_stStream.mtx);
    g_stStream.s32AudioCodec = s32Codec;
    pthread_mutex_unlock(&g_stStream.mtx);
    return XRS_OK;
}

/*!
*  @brief 通用推送实现
*  @param pData        码流数据
*  @param s32DataLen   数据长度
*  @param s32FrameType 帧类型（XRS_FRAME_TYPE_E）
*  @param s32Stream    码流索引（XRS_STREAM_E）
*  @param u32Sec/u32Usec 时间戳
*  @return XRS_OK 成功
*/
static int32_t PushFrame(const uint8_t *pData, int32_t s32DataLen, int32_t s32FrameType, int32_t s32Stream,
                         uint32_t u32Sec, uint32_t u32Usec)
{
    if (NULL == pData || s32DataLen <= 0)
    {
        return XRS_ERR_PARAM;
    }

    int32_t s32Total = (int32_t)sizeof(XRS_FRAME_HEAD_S) + s32DataLen;

    /* 帧头 + 负载一次性组好，再交给消费方 */
    pthread_mutex_lock(&g_stStream.mtx);

    if (!g_stStream.bInited)
    {
        pthread_mutex_unlock(&g_stStream.mtx);
        return XRS_ERR_NOT_INIT;
    }

    /* 未注册消费方：码流无接收者，直接丢弃，属正常状态 */
    if (NULL == g_stStream.pfnSink)
    {
        pthread_mutex_unlock(&g_stStream.mtx);
        return XRS_OK;
    }

    uint8_t *pBuf;
    uint32_t u32BufSize;
    if (XRS_STREAM_AUDIO == s32Stream)
    {
        pBuf = g_stStream.stBuf.abAudioBuf;
        u32BufSize = (uint32_t)sizeof(g_stStream.stBuf.abAudioBuf);
    }
    else
    {
        pBuf = g_stStream.stBuf.abVideoBuf;
        u32BufSize = (uint32_t)sizeof(g_stStream.stBuf.abVideoBuf);
    }

    if ((uint32_t)s32Total > u32BufSize)
    {
        pthread_mutex_unlock(&g_stStream.mtx);
        XRS_LOG_E("frame too large, len=%d, buf=%u", s32Total, u32BufSize);
        return XRS_ERR_NOMEM;
    }

    XRS_FRAME_HEAD_S stHead;
    memset(&stHead, 0, sizeof(stHead));
    stHead.DataPacketStartCode = XRS_FRAME_START_CODE;
    stHead.FrameType = (unsigned char)s32FrameType;

    int64_t s64CurUs = (int64_t)u32Sec * 1000000LL + (int64_t)u32Usec;
    if (XRS_STREAM_AUDIO == s32Stream)
    {
        stHead.FrameNo = g_stStream.u32AudioNo++;
        stHead.byLoadType = AudioCodecToLoadType(g_stStream.s32AudioCodec);
        stHead.ShowTime = CalcShowTime(s64CurUs, &g_stStream.s64LastAudioUs);
    }
    else
    {
        stHead.FrameNo = g_stStream.u32VideoNo++;
        stHead.byLoadType = VideoCodecToLoadType(g_stStream.s32VideoCodec);
        stHead.ShowTime = CalcShowTime(s64CurUs, &g_stStream.s64LastVideoUs);
    }
    stHead.u32RealTimeSec = u32Sec;
    stHead.u32RealTimeUSec = u32Usec;
    stHead.nOverloadLen = (unsigned int)s32DataLen;

    memcpy(pBuf, &stHead, sizeof(XRS_FRAME_HEAD_S));
    memcpy(pBuf + sizeof(XRS_FRAME_HEAD_S), pData, (size_t)s32DataLen);

    /* 回调期间持有锁：保证静态缓冲不会被另一路回调覆盖；
     * 消费方实现必须快速返回，不得在回调内反向调用 xrssdk 推送接口。 */
    int32_t s32Ret = g_stStream.pfnSink(pBuf, s32Total, s32Stream, s32FrameType, s64CurUs, g_stStream.pSinkUser);
    pthread_mutex_unlock(&g_stStream.mtx);

    if (0 != s32Ret)
    {
        XRS_LOG_W("frame rejected by sink, ret=%d", s32Ret);
        return XRS_ERR_INTERNAL;
    }
    return XRS_OK;
}

int32_t Xrs_Stream_PushVideo(const uint8_t *pData, int32_t s32DataLen, int32_t bIsIFrame, uint32_t u32Sec,
                             uint32_t u32Usec)
{
    return PushFrame(pData, s32DataLen, bIsIFrame ? XRS_FRAME_TYPE_MAIN_I : XRS_FRAME_TYPE_MAIN_P, XRS_STREAM_MAIN,
                     u32Sec, u32Usec);
}

int32_t Xrs_Stream_PushAudio(const uint8_t *pData, int32_t s32DataLen, uint32_t u32Sec, uint32_t u32Usec)
{
    return PushFrame(pData, s32DataLen, XRS_FRAME_TYPE_AUDIO, XRS_STREAM_AUDIO, u32Sec, u32Usec);
}
