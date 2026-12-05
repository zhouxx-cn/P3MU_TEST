/*!
* \file rtsp_debug.c
* \brief 调试用 RTSP 服务实现：从 CircleQueue 取主码流对外发送
*/

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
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

static rtsp_demo_handle s_hDemo = NULL;            /* RTSP 服务端句柄 */
static rtsp_session_handle s_hVideoSession = NULL; /* RTSP 会话句柄（视频） */
static rtsp_session_handle s_hAudioSession = NULL; /* RTSP 会话句柄（音频） */
static pthread_t s_hThread;                        /* 拉流线程 */
static volatile int s_s32Running = 0;              /* 拉流线程运行标志 */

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
            /* 取到一帧音频，经 RTSP 发送；帧内存由队列持有，发完即释放 */
            rtsp_tx_audio(s_hAudioSession, (stFrame.pData + sizeof(PRIVATEFRAMEHEADER)),
                          (stFrame.s32DataSize - sizeof(PRIVATEFRAMEHEADER)), (uint64_t)stFrame.s64Timestamp);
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

    /* 音频码流 G711U */
    rtsp_set_audio(s_hAudioSession, RTSP_CODEC_ID_AUDIO_G711U, NULL, 0);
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
