/*!
* \file rtsp_debug.c
* \brief 调试用 RTSP 服务实现：从 CircleQueue 取主码流对外发送
*/

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "rtsp.h"
#include "rtsp_debug.h"
#include "CQAdapter.h"
#include "common_pub.h"
#include "global_macro.h"
#include "LogManager.h"

#define RTSP_DEBUG_PORT (8554)            /* RTSP 服务端口 */
#define RTSP_DEBUG_VIDEO_PATH ("/live/0") /* RTSP 访问路径（视频） */
#define RTSP_DEBUG_AUDIO_PATH ("/live/1") /* RTSP 访问路径（音频） */
#define RTSP_DEBUG_IDLE_US (10 * 1000)    /* 无新帧时的等待间隔（微秒） */

/* 音频格式开关：定义则推 AAC（自动补 ADTS 头），注释掉则推 G711U（帧直接透传） */
//#define RTSP_DEBUG_AUDIO_USE_AAC

#ifdef RTSP_DEBUG_AUDIO_USE_AAC
/*
 * AAC 走 RTSP 时库要求帧类型为 ADTS（见 rtsp.h 中 RTSP_CODEC_ID_AUDIO_AAC 注释）：
 * codec_data 传 NULL 时库需从首帧 ADTS 头解析 AudioSpecificConfig 填 SDP，
 * 发送时 rtp_enc_aac 也依赖 ADTS 头剥离后按 RFC3640 打包。
 * 而基线 AENC 输出的是裸 AAC（无 ADTS），故在此按固定编码参数补 7 字节 ADTS 头。
 * 参数与音频模块实际编码配置保持一致：AACLC、8KHz（采样率索引 11）、单声道。
 * 注意：若改用 G711U，需同步修改音频模块编码配置，二者必须一致。
 */
#define RTSP_DEBUG_AAC_ADTS_HDR_LEN (7)       /* ADTS 头长度（protection_absent=1，无 CRC） */
#define RTSP_DEBUG_AAC_PROFILE (1)            /* ADTS profile：AACLC（AOT-1） */
#define RTSP_DEBUG_AAC_FREQ_IDX (11)          /* 采样率索引：8000Hz */
#define RTSP_DEBUG_AAC_CHANNELS (1)           /* 声道配置：单声道 */
#define RTSP_DEBUG_AAC_TX_BUF_SIZE (8 * 1024) /* ADTS 组帧缓冲，须覆盖队列最大音频帧 */
#endif

static rtsp_demo_handle s_hDemo = NULL;            /* RTSP 服务端句柄 */
static rtsp_session_handle s_hVideoSession = NULL; /* RTSP 会话句柄（视频） */
static rtsp_session_handle s_hAudioSession = NULL; /* RTSP 会话句柄（音频） */
static pthread_t s_hThread;                        /* 拉流线程 */
static volatile int s_s32Running = 0;              /* 拉流线程运行标志 */

#ifdef RTSP_DEBUG_AUDIO_USE_AAC
/*!
* \brief 构造 7 字节 ADTS 头（MPEG-4、无 CRC），参数固定为 AACLC/8KHz/单声道
* \param pHdr 输出缓冲，至少 RTSP_DEBUG_AAC_ADTS_HDR_LEN 字节
* \param s32AuLen 裸 AAC 帧长度（不含 ADTS 头），帧总长 = 头 + s32AuLen
*/
static void rtsp_debug_build_adts_header(uint8_t *pHdr, int32_t s32AuLen)
{
    int32_t s32Total = RTSP_DEBUG_AAC_ADTS_HDR_LEN + s32AuLen;

    pHdr[0] = 0xFF; /* 同步字高 8 位 */
    pHdr[1] = 0xF1; /* 同步字低 4 位 + MPEG-4 + layer 0 + 无 CRC */
    pHdr[2] =
        (uint8_t)((RTSP_DEBUG_AAC_PROFILE << 6) | (RTSP_DEBUG_AAC_FREQ_IDX << 2) | (RTSP_DEBUG_AAC_CHANNELS >> 2));
    pHdr[3] = (uint8_t)(((RTSP_DEBUG_AAC_CHANNELS & 0x3) << 6) | ((s32Total >> 11) & 0x3));
    pHdr[4] = (uint8_t)((s32Total >> 3) & 0x3F);
    pHdr[5] = (uint8_t)(((s32Total & 0x7) << 5) | 0x1F); /* 尾 5 位为 buffer fullness 固定值 */
    pHdr[6] = 0xFC;
}
#endif /* RTSP_DEBUG_AUDIO_USE_AAC */

/*!
* \brief 拉流线程：等待 CircleQueue 就绪后循环取视频与音频流并经 RTSP 发送
*/
static void *rtsp_debug_pullthread(void *arg)
{
    UNUSED(arg);
    PRT_TID_NAME("rtsp_debug");
    int32_t s32Ret;
    CQ_ADAPTER_USER hVideoUser = 0;
    CQ_ADAPTER_USER hAudioUser = 0;
    CQ_ADAPTER_FRAME_S stFrame;
#ifdef RTSP_DEBUG_AUDIO_USE_AAC
    uint8_t abAdtsBuf[RTSP_DEBUG_AAC_TX_BUF_SIZE];
#endif

    /* 等待循环缓冲区模块就绪（启动流程中本模块可能先于 CQAdapter 初始化） */
    while (s_s32Running && !CQAdapter_IsInited())
    {
        sleep(1);
    }
    if (!s_s32Running)
    {
        return NULL;
    }

    s32Ret =
        CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_MAIN, CQ_ADAPTER_START_NEWEST, 0, &hVideoUser);
    if (s32Ret != CQ_ADAPTER_OK)
    {
        OPEN_LOG_E("[RTSP] CQAdapter_AddUserEx video failed(%d)\n", s32Ret);
        return NULL;
    }

    s32Ret =
        CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_AUDIO, CQ_ADAPTER_START_NEWEST, 0, &hAudioUser);
    if (s32Ret != CQ_ADAPTER_OK)
    {
        OPEN_LOG_E("[RTSP] CQAdapter_AddUserEx audio failed(%d)\n", s32Ret);
        return NULL;
    }

    OPEN_LOG_I("[RTSP] pull video stream start, url rtsp://<ip>:%d%s\n", RTSP_DEBUG_PORT, RTSP_DEBUG_VIDEO_PATH);
    OPEN_LOG_I("[RTSP] pull audio stream start, url rtsp://<ip>:%d%s\n", RTSP_DEBUG_PORT, RTSP_DEBUG_AUDIO_PATH);

    while (s_s32Running)
    {
        s32Ret = CQAdapter_GetData(hVideoUser, &stFrame);
        if (s32Ret == CQ_ADAPTER_OK)
        {
            /* 取到一帧主码流，经 RTSP 发送；帧内存由队列持有，发完即释放 */
            rtsp_tx_video(s_hVideoSession, (stFrame.pData + sizeof(PRIVATEFRAMEHEADER)),
                          (stFrame.s32DataSize - sizeof(PRIVATEFRAMEHEADER)), (uint64_t)stFrame.s64Timestamp);
            CQAdapter_ReleaseData(hVideoUser);
        }

        int32_t s32AudioRet = CQAdapter_GetData(hAudioUser, &stFrame);
        if (s32AudioRet == CQ_ADAPTER_OK)
        {
#ifdef RTSP_DEBUG_AUDIO_USE_AAC
            /* 队列持有帧内存，剥离私有帧头后取裸 AAC 负载 */
            const uint8_t *pAu = stFrame.pData + sizeof(PRIVATEFRAMEHEADER);
            int32_t s32AuSize = stFrame.s32DataSize - (int32_t)sizeof(PRIVATEFRAMEHEADER);

            if ((pAu[0] == 0xFF) && ((pAu[1] & 0xF0) == 0xF0))
            {
                /* 已是 ADTS 帧（如后续编码端格式变化），直接透传避免双重头 */
                rtsp_tx_audio(s_hAudioSession, pAu, s32AuSize, (uint64_t)stFrame.s64Timestamp);
            }
            else if ((s32AuSize + RTSP_DEBUG_AAC_ADTS_HDR_LEN) <= (int32_t)sizeof(abAdtsBuf))
            {
                /* 裸 AAC 补 ADTS 头后发送；库将从首帧 ADTS 解析 AudioSpecificConfig */
                rtsp_debug_build_adts_header(abAdtsBuf, s32AuSize);
                memcpy(abAdtsBuf + RTSP_DEBUG_AAC_ADTS_HDR_LEN, pAu, (size_t)s32AuSize);
                rtsp_tx_audio(s_hAudioSession, abAdtsBuf, s32AuSize + RTSP_DEBUG_AAC_ADTS_HDR_LEN,
                              (uint64_t)stFrame.s64Timestamp);
            }
            else
            {
                OPEN_LOG_E("[RTSP] audio frame too large(%d), drop\n", s32AuSize);
            }
#else
            /* G711U 裸帧直接透传，库对 G711 无需 codec_data */
            rtsp_tx_audio(s_hAudioSession, (stFrame.pData + sizeof(PRIVATEFRAMEHEADER)),
                          (stFrame.s32DataSize - sizeof(PRIVATEFRAMEHEADER)), (uint64_t)stFrame.s64Timestamp);
#endif
            CQAdapter_ReleaseData(hAudioUser);
        }

        if (s32Ret != CQ_ADAPTER_OK && s32AudioRet != CQ_ADAPTER_OK)
        {
            /* 暂无新帧（含缓冲区无 I 帧），处理 RTSP 信令后等待 */
            rtsp_do_event(s_hDemo);
            usleep(RTSP_DEBUG_IDLE_US);
        }
    }

    CQAdapter_DeleteUser(hVideoUser);
    CQAdapter_DeleteUser(hAudioUser);

    OPEN_LOG_I("[RTSP] pull stream stop\n");
    return NULL;
}

int rtsp_debug_init(void)
{
    if (s_s32Running)
    {
        return 0;
    }

    s_hDemo = rtsp_new_demo(RTSP_DEBUG_PORT);
    if (NULL == s_hDemo)
    {
        OPEN_LOG_E("[RTSP] rtsp_new_demo failed\n");
        return -1;
    }

    s_hVideoSession = rtsp_new_session(s_hDemo, RTSP_DEBUG_VIDEO_PATH);
    if (NULL == s_hVideoSession)
    {
        OPEN_LOG_E("[RTSP] rtsp_new_session failed\n");
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
        return -1;
    }

    s_hAudioSession = rtsp_new_session(s_hDemo, RTSP_DEBUG_AUDIO_PATH);
    if (NULL == s_hAudioSession)
    {
        OPEN_LOG_E("[RTSP] rtsp_new_session failed\n");
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
        return -1;
    }

    /* 主码流 H.265；codec_data 传 NULL，SPS/PPS/VPS 随 I 帧从码流解析 */
    rtsp_set_video(s_hVideoSession, RTSP_CODEC_ID_VIDEO_H265, NULL, 0);
    rtsp_sync_video_ts(s_hVideoSession, rtsp_get_reltime(), rtsp_get_ntptime());

#ifdef RTSP_DEBUG_AUDIO_USE_AAC
    /* 音频码流 AAC；codec_data 传 NULL，AudioSpecificConfig 随首帧 ADTS 头解析 */
    rtsp_set_audio(s_hAudioSession, RTSP_CODEC_ID_AUDIO_AAC, NULL, 0);
#else
    /* 音频码流 G711U；codec_data 为 NULL */
    rtsp_set_audio(s_hAudioSession, RTSP_CODEC_ID_AUDIO_G711U, NULL, 0);
#endif
    rtsp_sync_audio_ts(s_hAudioSession, rtsp_get_reltime(), rtsp_get_ntptime());

    s_s32Running = 1;
    if (pthread_create(&s_hThread, NULL, rtsp_debug_pullthread, NULL) != 0)
    {
        OPEN_LOG_E("[RTSP] create pull thread failed\n");
        s_s32Running = 0;
        rtsp_del_session(s_hVideoSession);
        s_hVideoSession = NULL;
        rtsp_del_session(s_hAudioSession);
        s_hAudioSession = NULL;
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
        return -1;
    }

    return 0;
}

void rtsp_debug_deinit(void)
{
    if (!s_s32Running)
    {
        return;
    }

    s_s32Running = 0;
    pthread_join(s_hThread, NULL);

    if (NULL != s_hVideoSession)
    {
        rtsp_del_session(s_hVideoSession);
        s_hVideoSession = NULL;
    }
    if (NULL != s_hAudioSession)
    {
        rtsp_del_session(s_hAudioSession);
        s_hAudioSession = NULL;
    }
    if (NULL != s_hDemo)
    {
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
    }
}
