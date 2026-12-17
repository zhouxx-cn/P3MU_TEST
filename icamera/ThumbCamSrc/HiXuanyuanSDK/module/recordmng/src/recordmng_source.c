/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: source file of recordmng source
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_source.h"
#include <pthread.h>
#include <errno.h>
#include <unistd.h>
#include "recordmng_define.h"
#include "securec.h"
#include "ss_appcomm_util.h"
#include "CQAdapter.h"
#include "common_pub.h"
#include "global_macro.h"

#define RECMNG_BUFFER_WRITE_FRAME_RETURN_IF_FAIL(ret, errCode)                                                         \
    if ((ret) != TD_SUCCESS)                                                                                           \
    {                                                                                                                  \
        if ((ret) == OT_ERR_RECORD_BUFFER_WRITE_FRAME_FAIL)                                                            \
        {                                                                                                              \
            MLOGD("Error Code:[0x%08X]\n", ret);                                                                       \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            MLOGE("Error Code:[0x%08X]\n", ret);                                                                       \
        }                                                                                                              \
        return (errCode);                                                                                              \
    }

/* ===================== ThumbCam 适配：CircleQueue 数据源 =====================
 * 原实现经 SS_MAPI_VENC 回调取流；ThumbCam 无 mapi 层，编码码流由 xrssdk
 * 取流线程统一入 CircleQueue（含 PRIVATEFRAMEHEADER 帧头），录像作为队列
 * 消费者取流写封装，与预览/回放共用同一路码流，编码启停仍由业务状态机控制。 */
#define RECMNG_FEED_FRAME_HDR_SIZE ((td_u32)sizeof(PRIVATEFRAMEHEADER))
#define RECMNG_FEED_POLL_US (5000) /* 队列无数据时的轮询间隔，避免线程空转占满 CPU */
#define RECMNG_FEED_STACK_SIZE (128 * 1024)

/*! 视频取流线程上下文：单任务单视频源，静态单实例足够 */
typedef struct
{
    td_bool bRun;                    /* 线程运行标志，Stop 清零后线程退出 */
    pthread_t tid;                   /* 取流线程句柄 */
    td_bool bThreadValid;            /* tid 是否有效（可 join） */
    CQ_ADAPTER_USER hCqUser;         /* CircleQueue 消费者句柄 */
    TD_MW_PTR *recObj;               /* recorder_pro 对象（二级指针，同原 mapi 回调约定） */
    OT_Track_Source_Handle trackSrc; /* 码流轨句柄 */
    /* 音频轨句柄：StartAudioSrc（recorder_pro 线程）写入、feed 线程读取，
     * 跨线程访问用原子操作，避免读写撕裂 */
    OT_Track_Source_Handle audioTrackSrc;
} RECMNG_VideoFeedCtx;

static RECMNG_VideoFeedCtx g_videoFeed = {TD_FALSE, 0, TD_FALSE, 0, TD_NULL, TD_NULL, TD_NULL};

static OT_RECMNG_MediaOps g_recmngMediaOps;

td_s32 RECMNG_InitMediaOps(const OT_RECMNG_MediaOps *mediaOps)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->getVideoInfoCb, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->startVencCb, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->stopVencCb, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->getAudioInfoCb, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->startAencCb, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps->stopAencCb, OT_RECMNG_EINVAL);

    g_recmngMediaOps.getVideoInfoCb = mediaOps->getVideoInfoCb;
    g_recmngMediaOps.startVencCb = mediaOps->startVencCb;
    g_recmngMediaOps.stopVencCb = mediaOps->stopVencCb;
    g_recmngMediaOps.getAudioInfoCb = mediaOps->getAudioInfoCb;
    g_recmngMediaOps.startAencCb = mediaOps->startAencCb;
    g_recmngMediaOps.stopAencCb = mediaOps->stopAencCb;

    if ((mediaOps->startPrivDataCb != TD_NULL) && (mediaOps->stopPrivDataCb != TD_NULL) &&
        (mediaOps->getPrivDataInfoCb != TD_NULL))
    {
        g_recmngMediaOps.startPrivDataCb = mediaOps->startPrivDataCb;
        g_recmngMediaOps.stopPrivDataCb = mediaOps->stopPrivDataCb;
        g_recmngMediaOps.getPrivDataInfoCb = mediaOps->getPrivDataInfoCb;
    }
    else
    {
        g_recmngMediaOps.startPrivDataCb = TD_NULL;
        g_recmngMediaOps.stopPrivDataCb = TD_NULL;
        g_recmngMediaOps.getPrivDataInfoCb = TD_NULL;
    }
    return TD_SUCCESS;
}

td_void RECMNG_DeinitMediaOps(td_void)
{
    errno_t errCode = memset_s(&g_recmngMediaOps, sizeof(OT_RECMNG_MediaOps), 0x0, sizeof(OT_RECMNG_MediaOps));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");
}

td_void RECMNG_GetMediaOps(OT_RECMNG_MediaOps **mediaOps)
{
    *mediaOps = &g_recmngMediaOps;
}

/*! 取流线程：从 CircleQueue 取主码流+音频帧，剥离帧头后按轨分流写封装。
 *  队列以 COPY 模式持有数据副本，GetData 期间节点引用计数归本线程，ReleaseData 即归还。 */
static td_void *RECMNG_VideoFeedThread(td_void *arg)
{
    RECMNG_VideoFeedCtx *feed = (RECMNG_VideoFeedCtx *)arg;
    PRT_TID_NAME("recmng_feed");

    while (feed->bRun)
    {
        CQ_ADAPTER_FRAME_S stFrame;
        td_s32 ret = CQAdapter_GetData(feed->hCqUser, &stFrame);
        if (ret != CQ_ADAPTER_OK)
        {
            /* 队列无数据（编码未启动或已消费追平生产）：短暂休眠避免空转 */
            usleep(RECMNG_FEED_POLL_US);
            continue;
        }

        if ((stFrame.pData == TD_NULL) || (stFrame.s32DataSize <= (td_s32)RECMNG_FEED_FRAME_HDR_SIZE))
        {
            MLOGE("invalid cq frame size[%d]\n", stFrame.s32DataSize);
            (td_void) CQAdapter_ReleaseData(feed->hCqUser);
            continue;
        }

        /* 按帧类型分流目标轨：音频帧走音轨（音轨未启动或已停止则丢弃，
         * 属正常窗口期），其余帧走视频轨 */
        OT_Track_Source_Handle dstTrack = feed->trackSrc;
        td_bool bKeyFrame = TD_FALSE;
        if (stFrame.s32FrameType == CQ_FRAME_TYPE_AUDIO)
        {
            dstTrack = __atomic_load_n(&feed->audioTrackSrc, __ATOMIC_ACQUIRE);
            if (dstTrack == TD_NULL)
            {
                (td_void) CQAdapter_ReleaseData(feed->hCqUser);
                continue;
            }
            bKeyFrame = TD_TRUE; /* 音频帧无关键帧概念，全部按可独立解码语义写入 */
        }
        else
        {
            bKeyFrame = (stFrame.s32FrameType == CQ_FRAME_TYPE_MAIN_I) ? TD_TRUE : TD_FALSE;
        }

        /* 队列中的帧 = PRIVATEFRAMEHEADER + 纯码流，封装写盘前剥离帧头 */
        OT_REC_FRAME_DATA_S frameData;
        frameData.u32SliceCnt = 1;
        frameData.u64TimeStamp = (td_u64)stFrame.s64Timestamp; /* unix 微秒，与生产端同基准 */
        frameData.apu8SliceAddr[0] = stFrame.pData + RECMNG_FEED_FRAME_HDR_SIZE;
        frameData.au32SliceLen[0] = (td_u32)stFrame.s32DataSize - RECMNG_FEED_FRAME_HDR_SIZE;
        frameData.bKeyFrameFlag = bKeyFrame;

        ret = SS_REC_WriteData(*feed->recObj, dstTrack, &frameData);
        if (ret != TD_SUCCESS)
        {
            MLOGE("SS_REC_WriteData failed[0x%08x]\n", ret);
        }
        (td_void) CQAdapter_ReleaseData(feed->hCqUser);
    }
    return TD_NULL;
}

/* callback function of recorder_pro */
td_s32 RECMNG_StartVideoSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);

    td_s32 ret;
    RECMNG_TrackSrc *recmngTrackSrc = TD_NULL;

    ret = RECMNG_GetTrackSrc(trackSrc, recObj, &recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    /* 停止后重新启动任务（分片/暂停续录）时，取流线程仍存活则直接复用 */
    if (g_videoFeed.bThreadValid)
    {
        recmngTrackSrc->isStart = TD_TRUE;
        return TD_SUCCESS;
    }

    /* 订阅全部流（视频+音频），feed 线程内按帧类型分流到对应轨；
     * 起点取最近一个视频 IDR，保证封装文件首帧可解码 */
    ret = CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_ALL, CQ_ADAPTER_START_LATEST_IDR, 0,
                              &g_videoFeed.hCqUser);
    if (ret != CQ_ADAPTER_OK)
    {
        MLOGE("CQAdapter_AddUserEx failed[0x%08x]\n", ret);
        return TD_FAILURE;
    }

    g_videoFeed.recObj = recmngTrackSrc->recObj;
    g_videoFeed.trackSrc = trackSrc;
    g_videoFeed.bRun = TD_TRUE;

    pthread_attr_t stAttr;
    ret = pthread_attr_init(&stAttr);
    if (ret != 0)
    {
        MLOGE("pthread_attr_init failed[%d]\n", ret);
        goto START_FEED_ERR;
    }
    /* 线程仅做帧头剥离与封装写盘，小栈即可，嵌入式内存敏感 */
    ret = pthread_attr_setstacksize(&stAttr, RECMNG_FEED_STACK_SIZE);
    if (ret != 0)
    {
        MLOGE("pthread_attr_setstacksize failed[%d]\n", ret);
        (td_void) pthread_attr_destroy(&stAttr);
        goto START_FEED_ERR;
    }
    ret = pthread_create(&g_videoFeed.tid, &stAttr, RECMNG_VideoFeedThread, &g_videoFeed);
    (td_void) pthread_attr_destroy(&stAttr);
    if (ret != 0)
    {
        MLOGE("pthread_create failed[%d]\n", ret);
        goto START_FEED_ERR;
    }

    g_videoFeed.bThreadValid = TD_TRUE;
    recmngTrackSrc->isStart = TD_TRUE;
    MLOGI("video feed thread start\n");
    return TD_SUCCESS;

START_FEED_ERR:
    g_videoFeed.bRun = TD_FALSE;
    (td_void) CQAdapter_DeleteUser(g_videoFeed.hCqUser);
    g_videoFeed.hCqUser = 0;
    return TD_FAILURE;
}

/* callback function of recorder_pro */
td_s32 RECMNG_StopVideoSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);

    if (!g_videoFeed.bThreadValid)
    {
        return TD_SUCCESS;
    }

    /* 先停线程再删消费者：join 保证线程用完的节点已 ReleaseData 归还，
     * 不会出现队列销毁时节点引用悬挂 */
    g_videoFeed.bRun = TD_FALSE;
    td_s32 ret = pthread_join(g_videoFeed.tid, TD_NULL);
    if (ret != 0)
    {
        MLOGE("pthread_join failed[%d]\n", ret);
    }
    g_videoFeed.bThreadValid = TD_FALSE;

    ret = CQAdapter_DeleteUser(g_videoFeed.hCqUser);
    if (ret != CQ_ADAPTER_OK)
    {
        MLOGE("CQAdapter_DeleteUser failed[0x%08x]\n", ret);
    }
    g_videoFeed.hCqUser = 0;
    MLOGI("video feed thread stop\n");
    return TD_SUCCESS;
}

/* callback function of recorder_pro
 * 音频轨启动：在视频轨之后被调（feed 线程已由 StartVideoSrc 拉起），
 * 此处仅登记音轨句柄，帧分流在 feed 线程内完成。
 * ThumbCam 音频采集常开（XrsSdk），本回调不启停编码，startAencCb 同理。 */
td_s32 RECMNG_StartAudioSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);

    td_s32 ret;
    RECMNG_TrackSrc *recmngTrackSrc = TD_NULL;
    ret = RECMNG_GetTrackSrc(trackSrc, recObj, &recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    __atomic_store_n(&g_videoFeed.audioTrackSrc, trackSrc, __ATOMIC_RELEASE);
    recmngTrackSrc->isStart = TD_TRUE;
    MLOGI("audio track start\n");
    return TD_SUCCESS;
}

/* callback function of recorder_pro
 * 音频轨停止：仅清句柄（Release 后 feed 线程对音频帧丢弃），
 * 线程整体停由 StopVideoSrc 统一负责 */
td_s32 RECMNG_StopAudioSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);
    __atomic_store_n(&g_videoFeed.audioTrackSrc, TD_NULL, __ATOMIC_RELEASE);
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_StartPrivDataSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(g_recmngMediaOps.startPrivDataCb, TD_FAILURE);

    td_s32 ret;
    RECMNG_TrackSrc *recmngTrackSrc = TD_NULL;

    ret = RECMNG_GetTrackSrc(trackSrc, recObj, &recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    ret = g_recmngMediaOps.startPrivDataCb(trackSrc->s32PrivateHandle, (td_void *)recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    /* write empty private data */
    OT_REC_FRAME_DATA_S privData;
    privData.u64TimeStamp = 0;
    privData.apu8SliceAddr[0] = TD_NULL;
    privData.au32SliceLen[0] = 0;
    privData.bKeyFrameFlag = TD_FALSE;
    privData.u32SliceCnt = RECMNG_PRIV_DATA_SLICE_COUNT;

    ret = SS_REC_WriteData(recObj, trackSrc, &privData);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_StopPrivDataSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrc, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(g_recmngMediaOps.stopPrivDataCb, TD_FAILURE);

    td_s32 ret;
    RECMNG_TrackSrc *recmngTrackSrc = TD_NULL;

    ret = RECMNG_GetTrackSrc(trackSrc, recObj, &recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    ret = g_recmngMediaOps.stopPrivDataCb(trackSrc->s32PrivateHandle, (td_void *)recmngTrackSrc);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

static td_s32 RECMNG_GetH264Attr(const OT_MEDIA_VideoInfo *videoInfo, OT_Track_VideoSourceInfo_S *videoSrcInfo)
{
    videoSrcInfo->enCodecType = OT_TRACK_VIDEO_CODEC_H264;
    if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_CBR)
    {
        const OT_MEDIA_H264CbrAttr *cbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h264CbrAttr;
        videoSrcInfo->u32Gop = cbr->cbrAttr.gop;
        videoSrcInfo->frameRate = cbr->cbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = cbr->cbrAttr.bitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_VBR)
    {
        const OT_MEDIA_H264VbrAttr *vbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h264VbrAttr;
        videoSrcInfo->u32Gop = vbr->vbrAttr.gop;
        videoSrcInfo->frameRate = vbr->vbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = vbr->vbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_CVBR)
    {
        const OT_MEDIA_H264CvbrAttr *cvbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h264CvbrAttr;
        videoSrcInfo->u32Gop = cvbr->cvbrAttr.gop;
        videoSrcInfo->frameRate = cvbr->cvbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = cvbr->cvbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_QVBR)
    {
        const OT_MEDIA_H264H265QvbrAttr *qvbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h264QvbrAttr;
        videoSrcInfo->u32Gop = qvbr->qvbrAttr.gop;
        videoSrcInfo->frameRate = qvbr->qvbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = qvbr->qvbrAttr.targetBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_AVBR)
    {
        const OT_MEDIA_H264AvbrAttr *avbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h264AvbrAttr;
        videoSrcInfo->u32Gop = avbr->avbrAttr.gop;
        videoSrcInfo->frameRate = avbr->avbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = avbr->avbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else
    {
        MLOGE("Invalid Venc RC mode[%u]\n", videoInfo->vencChnAttr.rcAttr.rcMode);
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetH265Attr(const OT_MEDIA_VideoInfo *videoInfo, OT_Track_VideoSourceInfo_S *videoSrcInfo)
{
    videoSrcInfo->enCodecType = OT_TRACK_VIDEO_CODEC_H265;
    if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_CBR)
    {
        const OT_MEDIA_H265CbrAttr *cbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h265CbrAttr;
        videoSrcInfo->u32Gop = cbr->cbrAttr.gop;
        videoSrcInfo->frameRate = cbr->cbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = cbr->cbrAttr.bitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_VBR)
    {
        const OT_MEDIA_H265VbrAttr *vbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h265VbrAttr;
        videoSrcInfo->u32Gop = vbr->vbrAttr.gop;
        videoSrcInfo->frameRate = vbr->vbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = vbr->vbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_CVBR)
    {
        const OT_MEDIA_H265CvbrAttr *cvbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h265CvbrAttr;
        videoSrcInfo->u32Gop = cvbr->cvbrAttr.gop;
        videoSrcInfo->frameRate = cvbr->cvbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = cvbr->cvbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_QVBR)
    {
        const OT_MEDIA_H264H265QvbrAttr *qvbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h265QvbrAttr;
        videoSrcInfo->u32Gop = qvbr->qvbrAttr.gop;
        videoSrcInfo->frameRate = qvbr->qvbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = qvbr->qvbrAttr.targetBitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_AVBR)
    {
        const OT_MEDIA_H265AvbrAttr *avbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.h265AvbrAttr;
        videoSrcInfo->u32Gop = avbr->avbrAttr.gop;
        videoSrcInfo->frameRate = (td_float)avbr->avbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = avbr->avbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else
    {
        MLOGE("Invalid Venc RC mode[%u]\n", videoInfo->vencChnAttr.rcAttr.rcMode);
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetMjpegAttr(const OT_MEDIA_VideoInfo *videoInfo, OT_Track_VideoSourceInfo_S *videoSrcInfo)
{
    videoSrcInfo->enCodecType = OT_TRACK_VIDEO_CODEC_MJPEG;
    if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_CBR)
    {
        const OT_MEDIA_MjpegCbrAttr *cbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.mjpegCbrAttr;
        videoSrcInfo->u32Gop = cbr->cbrAttr.gop;
        videoSrcInfo->frameRate = cbr->cbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = cbr->cbrAttr.bitRate << RECMNG_KBIT_TO_BIT;
    }
    else if (videoInfo->vencChnAttr.rcAttr.rcMode == OT_MAPI_VENC_RC_MODE_VBR)
    {
        const OT_MEDIA_MjpegVbrAttr *vbr = &videoInfo->vencChnAttr.rcAttr.vencAttr.mjpegVbrAttr;
        videoSrcInfo->u32Gop = vbr->vbrAttr.gop;
        videoSrcInfo->frameRate = vbr->vbrAttr.dstFrameRate;
        videoSrcInfo->u32BitRate = vbr->vbrAttr.maxBitRate << RECMNG_KBIT_TO_BIT;
    }
    else
    {
        MLOGE("Invalid Venc RC mode[%u]\n", videoInfo->vencChnAttr.rcAttr.rcMode);
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

td_s32 RECMNG_GetVideoInfo(td_handle vencHdl, OT_Track_VideoSourceInfo_S *videoSrcInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(videoSrcInfo, TD_FAILURE);

    td_s32 ret;
    OT_MEDIA_VideoInfo videoInfo;
    ret = g_recmngMediaOps.getVideoInfoCb(vencHdl, &videoInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    switch (videoInfo.vencChnAttr.payloadTypeAttr.type)
    {
    case OT_MAPI_PAYLOAD_TYPE_H264:
        ret = RECMNG_GetH264Attr(&videoInfo, videoSrcInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    case OT_MAPI_PAYLOAD_TYPE_H265:
        ret = RECMNG_GetH265Attr(&videoInfo, videoSrcInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    case OT_MAPI_PAYLOAD_TYPE_MJPEG:
        ret = RECMNG_GetMjpegAttr(&videoInfo, videoSrcInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    default:
        MLOGE("Invalid Venc Payload Type[%u]\n", videoInfo.vencChnAttr.payloadTypeAttr.type);
        return TD_FAILURE;
    }

    videoSrcInfo->u32Width = videoInfo.vencChnAttr.payloadTypeAttr.width;
    videoSrcInfo->u32Height = videoInfo.vencChnAttr.payloadTypeAttr.height;
    videoSrcInfo->fSpeed = 1; /* 1: PlayFrameRate is equal to VencFrameRate */

    ATTRIB_UNUSED TD_FLOAT dstFps = videoSrcInfo->frameRate;
    TD_U32 frameRate = (TD_U32)videoSrcInfo->frameRate;
    if (frameRate > 0xffff)
    { // if value > 0xffff, bit[31:16] is den ,bit[15:0] is num
        dstFps = (TD_FLOAT)(frameRate & 0xffff) / (TD_FLOAT)(frameRate >> 0x10);
    }
    MLOGD("VencCodecType[%d] RcMode[%d] FrameRate[0x%x - %f fps] Gop[%u] BitRate[%ukbps] Resolution[%ux%u]\n",
          videoSrcInfo->enCodecType, videoInfo.vencChnAttr.rcAttr.rcMode, frameRate, dstFps, videoSrcInfo->u32Gop,
          videoSrcInfo->u32BitRate >> RECMNG_KBIT_TO_BIT, videoSrcInfo->u32Width, videoSrcInfo->u32Height);

    return TD_SUCCESS;
}

td_s32 RECMNG_GetAudioInfo(td_handle aencHdl, OT_Track_AudioSourceInfo_S *audioSrcInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(audioSrcInfo, TD_FAILURE);

    td_s32 ret;
    OT_MEDIA_AudioInfo audioInfo;
    ret = g_recmngMediaOps.getAudioInfoCb(aencHdl, &audioInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    if (audioInfo.aencFormat == OT_MAPI_AUDIO_FORMAT_AACLC)
    {
        audioSrcInfo->enCodecType = OT_TRACK_AUDIO_CODEC_AAC;
    }
    else if (audioInfo.aencFormat == OT_MAPI_AUDIO_FORMAT_MP3)
    {
        audioSrcInfo->enCodecType = OT_TRACK_AUDIO_CODEC_MP3;
    }
    else if (audioInfo.aencFormat == OT_MAPI_AUDIO_FORMAT_G711U)
    {
        audioSrcInfo->enCodecType = OT_TRACK_AUDIO_CODEC_G711MU;
    }
    else
    {
        MLOGE("Invalid Aenc Format[%u]\n", audioInfo.aencFormat);
        return TD_FAILURE;
    }
    MLOGD("AencCodecType[%u]\n", audioSrcInfo->enCodecType);

    if (audioInfo.soundMode == OT_MAPI_AUDIO_SOUND_MODE_MONO)
    {
        audioSrcInfo->u32ChnCnt = 1; /* 1: mono channel */
    }
    else
    {
        audioSrcInfo->u32ChnCnt = 2; /* 2: double channel */
    }
    audioSrcInfo->u32SamplesPerFrame = audioInfo.pointNumPerFrame;
    audioSrcInfo->u16SampleBitWidth = audioInfo.sampleBitWidth;
    audioSrcInfo->u32SampleRate = audioInfo.sampleRate;
    audioSrcInfo->u32AvgBytesPerSec = audioInfo.avgBytesPerSec;

    MLOGD("ChnCnt[%u] SampleRate[%u] AvgBytesPerSec[%u] SamplesPerFrame[%u] SampleBitWidth[%u]\n",
          audioSrcInfo->u32ChnCnt, audioSrcInfo->u32SampleRate, audioSrcInfo->u32AvgBytesPerSec,
          audioSrcInfo->u32SamplesPerFrame, audioSrcInfo->u16SampleBitWidth);

    return TD_SUCCESS;
}

td_s32 RECMNG_GetPrivDataInfo(td_handle privDataHdl, OT_Track_PrivateSourceInfo_S *privSrcInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(privSrcInfo, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(g_recmngMediaOps.getPrivDataInfoCb, TD_FAILURE);

    td_s32 ret;
    OT_RECMNG_PrivDataInfo privDataInfo;
    ret = g_recmngMediaOps.getPrivDataInfoCb(privDataHdl, &privDataInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    privSrcInfo->u32PrivateData = 0;
    privSrcInfo->frameRate = (td_float)privDataInfo.frameRate;
    privSrcInfo->u32BytesPerSec = privDataInfo.byteRate;
    privSrcInfo->bStrictSync = privDataInfo.isStrictSync;

    return TD_SUCCESS;
}

/* ===================== ThumbCam 适配：缩略图源裁剪 =====================
 * 原内嵌/独立缩略图经 mapi VENC 回调取 JPEG 缩略流；ThumbCam 缩略图由拍照
 * 通道独立生成（thmType=OT_RECMNG_THM_TYPE_NONE），此处保留空实现供
 * ss_recordmng 的文件事件挂钩调用，维持模块间接口不变。 */
td_void RECMNG_StartThmSrc(RECMNG_TaskCtx *taskCtx)
{
    (td_void) taskCtx;
}

td_void RECMNG_StopThmSrc(RECMNG_TaskCtx *taskCtx)
{
    (td_void) taskCtx;
}
