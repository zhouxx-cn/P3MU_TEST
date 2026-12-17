/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: head file of mp4 muxer
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_MUXER_MP4_H
#define RECORDMNG_MUXER_MP4_H

#include "ss_recorder_pro.h"
#include "ot_track_source.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#if defined(CONFIG_RECORDMNG_MP4)
td_s32 RECMNG_CreateMp4Muxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj);

td_s32 RECMNG_DestroyMp4Muxer(TD_MW_PTR muxerObj);

td_s32 RECMNG_CreateMp4SlaveMuxer(const td_char *filename, const td_void *muxerCfg, TD_MW_PTR *muxerObj);

td_s32 RECMNG_DestroyMp4SlaveMuxer(TD_MW_PTR muxerObj);

td_s32 RECMNG_CreateMp4MuxerTrack(TD_MW_PTR muxerObj, OT_Track_Source_Handle trackSrcHdl, TD_MW_PTR *trackObj);

td_s32 RECMNG_WriteMp4MuxerFrame(TD_MW_PTR muxerObj, TD_MW_PTR trackObj, const OT_REC_FRAME_DATA_S *recFrameData,
    TD_U64 *fileSize);
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_MUXER_MP4_H */

