/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: source file of ts muxer
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_muxer_ts.h"
#include <pthread.h>
#include "recordmng_context.h"
#include "recordmng_define.h"
#ifdef RECMNG_SUPPORT_ASYNC_STOP
#include "recordmng_muxer_async.h"
#endif
#include "securec.h"

#if defined(CONFIG_RECORDMNG_TS)
/* callback function of recorder_pro */
td_s32 RECMNG_CreateTsMuxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filename, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerCfg, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    RECMNG_MuxerInfo *muxerInfo = (RECMNG_MuxerInfo *)muxerCfg;
    td_s32 ret = snprintf_s(muxerInfo->muxerCfg.tsCfg.aszFileName, OT_TS_MAX_FILE_NAME,
        OT_TS_MAX_FILE_NAME - 1, "%s", filename);
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    ret = SS_TS_Create(&muxerInfo->muxerCfg.tsCfg, muxerObj);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    muxerInfo->muxerObj = *muxerObj;
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_DestroyTsMuxer(TD_MW_PTR muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    td_s32 ret;
    td_u32 taskIdx;
    td_u32 fileIdx;

    ret = RECMNG_GetTaskAndFileIdx(muxerObj, &taskIdx, &fileIdx);
    if (ret != TD_SUCCESS) {
        goto END;
    }

    ret = RECMNG_DestroyMuxer(muxerObj, taskIdx, fileIdx);
    if (ret == TD_SUCCESS) {
        return ret;
    }

END:
    ret = SS_TS_DestroyAllStreams(muxerObj);
    if (ret != TD_SUCCESS) {
        MLOGE("Error Code[0x%08X]\n\n", ret);
    }
    ret = SS_TS_Destroy(muxerObj);
    if (ret != TD_SUCCESS) {
        MLOGE("Error Code[0x%08X]\n\n", ret);
    }
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_CreateTsSlaveMuxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerCfg, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);

    *muxerObj = ((RECMNG_MuxerInfo *)muxerCfg)->muxerObj;

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_DestroyTsSlaveMuxer(TD_MW_PTR muxerObj)
{
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetTsVideoTrackInfo(OT_Track_Source_Handle trackSrcHdl, OT_TS_STREAM_INFO_S *trackInfo)
{
    trackInfo->fSpeed = trackSrcHdl->unTrackSourceAttr.stVideoInfo.fSpeed;
    switch (trackSrcHdl->unTrackSourceAttr.stVideoInfo.enCodecType) {
        case OT_TRACK_VIDEO_CODEC_H264:
            trackInfo->enCodecID = OT_TS_CODEC_ID_H264;
            break;
        case OT_TRACK_VIDEO_CODEC_H265:
            trackInfo->enCodecID = OT_TS_CODEC_ID_H265;
            break;
        case OT_TRACK_VIDEO_CODEC_MJPEG:
            trackInfo->enCodecID = OT_TS_CODEC_ID_JPG;
            break;
        default:
            MLOGE("Invalid codeType[%d]\n", trackSrcHdl->unTrackSourceAttr.stVideoInfo.enCodecType);
            return TD_FAILURE;
    }
    MLOGD("Create Video Track\n");
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetTsAudioTrackInfo(OT_Track_Source_Handle trackSrcHdl, OT_TS_STREAM_INFO_S *trackInfo)
{
    switch (trackSrcHdl->unTrackSourceAttr.stAudioInfo.enCodecType) {
        case OT_TRACK_AUDIO_CODEC_AAC:
            trackInfo->enCodecID = OT_TS_CODEC_ID_AAC;
            break;
        case OT_TRACK_AUDIO_CODEC_MP3:
            trackInfo->enCodecID = OT_TS_CODEC_ID_MP3;
            break;
        default:
            MLOGE("Invalid audio codeType[%d], not support now\n",
                trackSrcHdl->unTrackSourceAttr.stAudioInfo.enCodecType);
            return TD_FAILURE;
    }
    MLOGD("Create Audio Track\n");
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_CreateTsMuxerTrack(TD_MW_PTR muxerObj, OT_Track_Source_Handle trackSrcHdl, TD_MW_PTR *trackObj)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackSrcHdl, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackObj, TD_FAILURE);

    td_s32 ret;
    OT_TS_STREAM_INFO_S trackInfo = {0};
    switch (trackSrcHdl->enTrackType) {
        case OT_TRACK_SOURCE_TYPE_VIDEO:
            ret = RECMNG_GetTsVideoTrackInfo(trackSrcHdl, &trackInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
            break;
        case OT_TRACK_SOURCE_TYPE_AUDIO:
            ret = RECMNG_GetTsAudioTrackInfo(trackSrcHdl, &trackInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
            break;
        case OT_TRACK_SOURCE_TYPE_PRIV:
            trackInfo.enCodecID = OT_TS_CODEC_ID_GPS;
            MLOGD("Create private data track\n");
            break;
        default:
            MLOGE("Invalid trackType[%d]\n", trackSrcHdl->enTrackType);
            return TD_FAILURE;
    }

    ret = SS_TS_CreateStream(muxerObj, trackObj, &trackInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
td_s32 RECMNG_WriteTsMuxerFrame(TD_MW_PTR muxerObj, TD_MW_PTR trackObj, const OT_REC_FRAME_DATA_S *frameData,
    TD_U64 *fileSize)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(trackObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(frameData, TD_FAILURE);
    td_s32 ret;
    /* if this is an empty private data frame, do not write to ts */
    if ((frameData->u64TimeStamp == 0) && (frameData->au32SliceLen[0] == 0)) {
        return TD_SUCCESS;
    }

    OT_TS_FRAME_DATA_S tsFrameData = {0};
    tsFrameData.bKeyFrameFlag = frameData->bKeyFrameFlag;
    tsFrameData.pu8DataBuffer = frameData->apu8SliceAddr[0];
    tsFrameData.u32DataLength = frameData->au32SliceLen[0];
    tsFrameData.u64TimeStamp = frameData->u64TimeStamp;

    ret =  SS_TS_WriteFrame(muxerObj, trackObj, &tsFrameData);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    *fileSize = SS_TS_GetFileSize(muxerObj);
    return TD_SUCCESS;
}

#endif

