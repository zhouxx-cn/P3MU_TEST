/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: source file of mp4 muxer
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_muxer_mp4.h"
#include <pthread.h>
#include "recordmng_context.h"
#include "recordmng_define.h"
#ifdef RECMNG_SUPPORT_ASYNC_STOP
#include "recordmng_muxer_async.h"
#endif
#include "securec.h"

#if defined(CONFIG_RECORDMNG_MP4)
/* callback function of recorder_pro */
td_s32 RECMNG_CreateMp4Muxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filename, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerCfg, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    RECMNG_MuxerInfo *muxerInfo = (RECMNG_MuxerInfo *)(muxerCfg);
    td_s32 ret = snprintf_s(muxerInfo->muxerCfg.mp4Cfg.aszFileName, OT_MP4_MAX_FILE_NAME, OT_MP4_MAX_FILE_NAME - 1,
                            "%s", filename);
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    ret = SS_MP4_Create(muxerObj, &muxerInfo->muxerCfg.mp4Cfg);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    muxerInfo->muxerObj = *muxerObj;
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_DestroyMp4Muxer(TD_MW_PTR muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    td_s32 ret;
    td_u32 fileIdx, taskIdx;

    ret = RECMNG_GetTaskAndFileIdx(muxerObj, &taskIdx, &fileIdx);
    if (ret != TD_SUCCESS)
    {
        goto END;
    }

    ret = RECMNG_DestroyMuxer(muxerObj, taskIdx, fileIdx);
    if (ret == TD_SUCCESS)
    {
        return ret;
    }

END:
    ret = SS_MP4_DestroyAllTracks(muxerObj, TD_NULL);
    if (ret != TD_SUCCESS)
    {
        MLOGE("Error Code[0x%08X]\n\n", ret);
    }
    ret = SS_MP4_Destroy(muxerObj, TD_NULL);
    if (ret != TD_SUCCESS)
    {
        MLOGE("Error Code[0x%08X]\n\n", ret);
    }
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_CreateMp4SlaveMuxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerCfg, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    *muxerObj = ((RECMNG_MuxerInfo *)muxerCfg)->muxerObj;

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_DestroyMp4SlaveMuxer(TD_MW_PTR muxerObj)
{
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetMp4VideoTrackInfo(OT_Track_Source_Handle trackSrcHdl, OT_MP4_TRACK_INFO_S *trackInfo)
{
    switch (trackSrcHdl->unTrackSourceAttr.stVideoInfo.enCodecType)
    {
    case OT_TRACK_VIDEO_CODEC_H264:
        trackInfo->stVideoInfo.enCodecID = OT_MP4_CODEC_ID_H264;
        break;
    case OT_TRACK_VIDEO_CODEC_H265:
        trackInfo->stVideoInfo.enCodecID = OT_MP4_CODEC_ID_H265;
        break;
    case OT_TRACK_VIDEO_CODEC_MJPEG:
        trackInfo->stVideoInfo.enCodecID = OT_MP4_CODEC_ID_MJPEG;
        break;
    default:
        MLOGE("Invalid trackType[%u]\n", trackSrcHdl->enTrackType);
        return TD_FAILURE;
    }

    trackInfo->enTrackType = OT_MP4_STREAM_VIDEO;
    trackInfo->u32TimeScale = RECMNG_MP4_VIDEO_TIME_SCALE;
    trackInfo->fSpeed = trackSrcHdl->unTrackSourceAttr.stVideoInfo.fSpeed;
    trackInfo->stVideoInfo.u32Width = trackSrcHdl->unTrackSourceAttr.stVideoInfo.u32Width;
    trackInfo->stVideoInfo.u32Height = trackSrcHdl->unTrackSourceAttr.stVideoInfo.u32Height;
    trackInfo->stVideoInfo.u32BitRate = trackSrcHdl->unTrackSourceAttr.stVideoInfo.u32BitRate;
    if (trackInfo->fSpeed < 1)
    { /* PlayFps < FrameRate, slow record */
        trackInfo->stVideoInfo.frameRate = trackSrcHdl->unTrackSourceAttr.stVideoInfo.frameRate * trackInfo->fSpeed;
    }
    else
    {
        trackInfo->stVideoInfo.frameRate = (td_float)trackSrcHdl->unTrackSourceAttr.stVideoInfo.frameRate;
    }
    td_s32 ret =
        snprintf_s(trackInfo->aszHdlrName, OT_MP4_MAX_HDLR_NAME, OT_MP4_MAX_HDLR_NAME - 1, "%s", "ShenShu VIDEO");
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    MLOGD("Create Video Track\n");

    return TD_SUCCESS;
}

static td_s32 RECMNG_GetMp4AudioTrackInfo(OT_Track_Source_Handle trackSrcHdl, OT_MP4_TRACK_INFO_S *trackInfo)
{
    trackInfo->enTrackType = OT_MP4_STREAM_AUDIO;
    trackInfo->u32TimeScale = trackSrcHdl->unTrackSourceAttr.stAudioInfo.u32SampleRate;
    trackInfo->fSpeed = 1;
    trackInfo->stAudioInfo.u32Channels = trackSrcHdl->unTrackSourceAttr.stAudioInfo.u32ChnCnt;
    trackInfo->stAudioInfo.u32SampleRate = trackSrcHdl->unTrackSourceAttr.stAudioInfo.u32SampleRate;
    trackInfo->stAudioInfo.u32SamplePerFrame = trackSrcHdl->unTrackSourceAttr.stAudioInfo.u32SamplesPerFrame;
    trackInfo->stAudioInfo.u16SampleSize = trackSrcHdl->unTrackSourceAttr.stAudioInfo.u16SampleBitWidth;
    if (trackSrcHdl->unTrackSourceAttr.stAudioInfo.enCodecType == OT_TRACK_AUDIO_CODEC_AAC)
    {
        trackInfo->stAudioInfo.enCodecID = OT_MP4_CODEC_ID_AACLC;
    }
    else if (trackSrcHdl->unTrackSourceAttr.stAudioInfo.enCodecType == OT_TRACK_AUDIO_CODEC_MP3)
    {
        trackInfo->stAudioInfo.enCodecID = OT_MP4_CODEC_ID_MP3;
    }
    else if (trackSrcHdl->unTrackSourceAttr.stAudioInfo.enCodecType == OT_TRACK_AUDIO_CODEC_G711MU)
    {
        trackInfo->stAudioInfo.enCodecID = OT_MP4_CODEC_ID_G711_U;
    }
    else
    {
        trackInfo->stAudioInfo.enCodecID = OT_MP4_CODEC_ID_BUTT;
    }
    td_s32 ret =
        snprintf_s(trackInfo->aszHdlrName, OT_MP4_MAX_HDLR_NAME, OT_MP4_MAX_HDLR_NAME - 1, "%s", "ShenShu AUDIO");
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    MLOGD("Create Audio Track\n");

    return TD_SUCCESS;
}

static td_s32 RECMNG_GetMp4PrivTrackInfo(OT_Track_Source_Handle trackSrcHdl, OT_MP4_TRACK_INFO_S *trackInfo)
{
    trackInfo->enTrackType = OT_MP4_STREAM_DATA;
    trackInfo->u32TimeScale = RECMNG_MP4_VIDEO_TIME_SCALE;
    trackInfo->fSpeed = 1;
    td_s32 ret =
        snprintf_s(trackInfo->aszHdlrName, OT_MP4_MAX_HDLR_NAME, OT_MP4_MAX_HDLR_NAME - 1, "%s", "ShenShu MetaData");
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    trackInfo->stDataInfo.u32Width = 0;
    trackInfo->stDataInfo.u32Height = 0;
    trackInfo->stDataInfo.frameRate = (td_float)trackSrcHdl->unTrackSourceAttr.stPrivInfo.frameRate;
    trackInfo->stDataInfo.enCodecID = OT_MP4_CODEC_ID_BUTT;
    MLOGD("Create private data track\n");

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_CreateMp4MuxerTrack(TD_MW_PTR muxerObj, OT_Track_Source_Handle trackSrcHdl, TD_MW_PTR *trackObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrcHdl, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackObj, TD_FAILURE);

    td_s32 ret;
    OT_MP4_TRACK_INFO_S trackInfo = {0};
    switch (trackSrcHdl->enTrackType)
    {
    case OT_TRACK_SOURCE_TYPE_VIDEO:
        ret = RECMNG_GetMp4VideoTrackInfo(trackSrcHdl, &trackInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    case OT_TRACK_SOURCE_TYPE_AUDIO:
        ret = RECMNG_GetMp4AudioTrackInfo(trackSrcHdl, &trackInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    case OT_TRACK_SOURCE_TYPE_PRIV:
        ret = RECMNG_GetMp4PrivTrackInfo(trackSrcHdl, &trackInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    default:
        MLOGE("Invalid trackType[%u]\n", trackSrcHdl->enTrackType);
        return TD_FAILURE;
    }

    ret = SS_MP4_CreateTrack(muxerObj, trackObj, &trackInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_WriteMp4MuxerFrame(TD_MW_PTR muxerObj, TD_MW_PTR trackObj, const OT_REC_FRAME_DATA_S *recFrameData,
                                 TD_U64 *fileSize)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recFrameData, TD_FAILURE);
    td_s32 ret;
    /* if this is an empty private data frame, do not write to mp4 */
    if ((recFrameData->u64TimeStamp == 0) && (recFrameData->au32SliceLen[0] == 0))
    {
        return TD_SUCCESS;
    }

    OT_MP4_FRAME_DATA_S mp4FrameData = {0};
    mp4FrameData.u64TimeStamp = recFrameData->u64TimeStamp;
    mp4FrameData.pu8DataBuffer = recFrameData->apu8SliceAddr[0];
    mp4FrameData.u32DataLength = recFrameData->au32SliceLen[0];
    mp4FrameData.bKeyFrameFlag = recFrameData->bKeyFrameFlag;

    ret = SS_MP4_WriteFrame(muxerObj, trackObj, &mp4FrameData);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    *fileSize = SS_MP4_GetFileSize(muxerObj);
    return TD_SUCCESS;
}

#endif
