/*!
 * \file rtsp_debug.c
 * \brief 调试用 RTSP 服务实现：从 CircleQueue 取主码流对外发送
 *
 * 对接方式（参考基线 sample_venc 的 RTSP 用法）：
 *   1. rtsp_new_demo(8554) 创建 RTSP 服务端，rtsp_new_session("/live/0") 建会话；
 *   2. rtsp_set_video 设置 H.265（codec_data 传 NULL，SPS/PPS/VPS 随 I 帧带出）；
 *   3. 拉流线程从 CircleQueue 以 CQ_ADAPTER_START_LATEST_IDR 策略取主码流，
 *      每帧经 rtsp_sever_tx_video 发送（时间戳用队列帧时间戳，unix 微秒）；
 *   4. 取流空闲时调用 rtsp_do_event 处理 RTSP 信令，保证客户端可随时接入。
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

#define RTSP_DEBUG_PORT (8554)         /* RTSP 服务端口 */
#define RTSP_DEBUG_PATH ("/live/0")    /* RTSP 访问路径 */
#define RTSP_DEBUG_IDLE_US (10 * 1000) /* 无新帧时的等待间隔（微秒） */

static rtsp_demo_handle s_hDemo = NULL;       /* RTSP 服务端句柄 */
static rtsp_session_handle s_hSession = NULL; /* RTSP 会话句柄 */
static pthread_t s_hThread;                   /* 拉流线程 */
static volatile int s_s32Running = 0;         /* 拉流线程运行标志 */

/*!
 * \brief 拉流线程：等待 CircleQueue 就绪后循环取主码流并经 RTSP 发送
 */
static void *rtsp_debug_pullthread(void *arg)
{
    UNUSED(arg);
    PRT_TID_NAME("rtsp_debug");
    int32_t s32Ret;
    CQ_ADAPTER_USER hUser = 0;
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

    /* 消费者：主码流，从最近的 I 帧开始取流 */
    s32Ret =
        CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_MAIN, CQ_ADAPTER_START_LATEST_IDR, 0, &hUser);
    if (s32Ret != CQ_ADAPTER_OK)
    {
        OPEN_LOG_E("[RTSP] CQAdapter_AddUserEx failed(%d)\n", s32Ret);
        return NULL;
    }
    OPEN_LOG_I("[RTSP] pull stream start, url rtsp://<ip>:%d%s\n", RTSP_DEBUG_PORT, RTSP_DEBUG_PATH);

    while (s_s32Running)
    {
        s32Ret = CQAdapter_GetData(hUser, &stFrame);
        if (s32Ret == CQ_ADAPTER_OK)
        {
            /* 取到一帧主码流，经 RTSP 发送；帧内存由队列持有，发完即释放 */
            rtsp_sever_tx_video(s_hDemo, s_hSession, (stFrame.pData + sizeof(PRIVATEFRAMEHEADER)),
                                (stFrame.s32DataSize - sizeof(PRIVATEFRAMEHEADER)), (uint64_t)stFrame.s64Timestamp);
            CQAdapter_ReleaseData(hUser);
        }
        else
        {
            /* 暂无新帧（含缓冲区无 I 帧），处理 RTSP 信令后等待 */
            rtsp_do_event(s_hDemo);
            usleep(RTSP_DEBUG_IDLE_US);
        }
    }

    CQAdapter_DeleteUser(hUser);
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

    s_hSession = rtsp_new_session(s_hDemo, RTSP_DEBUG_PATH);
    if (NULL == s_hSession)
    {
        OPEN_LOG_E("[RTSP] rtsp_new_session failed\n");
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
        return -1;
    }

    /* 主码流 H.265；codec_data 传 NULL，SPS/PPS/VPS 随 I 帧从码流解析 */
    rtsp_set_video(s_hSession, RTSP_CODEC_ID_VIDEO_H265, NULL, 0);
    rtsp_sync_video_ts(s_hSession, rtsp_get_reltime(), rtsp_get_ntptime());

    s_s32Running = 1;
    if (pthread_create(&s_hThread, NULL, rtsp_debug_pullthread, NULL) != 0)
    {
        OPEN_LOG_E("[RTSP] create pull thread failed\n");
        s_s32Running = 0;
        rtsp_del_session(s_hSession);
        s_hSession = NULL;
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
        return -1;
    }

    OPEN_LOG_I("[RTSP] server start, url rtsp://<ip>:%d%s\n", RTSP_DEBUG_PORT, RTSP_DEBUG_PATH);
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

    if (NULL != s_hSession)
    {
        rtsp_del_session(s_hSession);
        s_hSession = NULL;
    }
    if (NULL != s_hDemo)
    {
        rtsp_del_demo(s_hDemo);
        s_hDemo = NULL;
    }
}
