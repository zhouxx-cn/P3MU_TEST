/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2019. All rights reserved.
 * Description: head file of source
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_SOURCE_H
#define RECORDMNG_SOURCE_H

#include "recordmng_context.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 RECMNG_InitMediaOps(const OT_RECMNG_MediaOps *mediaOps);

td_void RECMNG_DeinitMediaOps(td_void);

td_void RECMNG_GetMediaOps(OT_RECMNG_MediaOps **mediaOps);

td_s32 RECMNG_StartVideoSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_StopVideoSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_StartAudioSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_StopAudioSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_StartPrivDataSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_StopPrivDataSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj);

td_s32 RECMNG_GetVideoInfo(td_handle vencHdl, OT_Track_VideoSourceInfo_S *videoSrcInfo);

td_s32 RECMNG_GetAudioInfo(td_handle aencHdl, OT_Track_AudioSourceInfo_S *audioSrcInfo);

td_s32 RECMNG_GetPrivDataInfo(td_handle privDataHdl, OT_Track_PrivateSourceInfo_S *privSrcInfo);

td_void RECMNG_StartThmSrc(RECMNG_TaskCtx *taskCtx);

td_void RECMNG_StopThmSrc(RECMNG_TaskCtx *taskCtx);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_SOURCE_H */

