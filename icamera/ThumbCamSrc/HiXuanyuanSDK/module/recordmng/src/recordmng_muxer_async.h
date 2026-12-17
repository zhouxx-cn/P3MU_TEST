/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2019. All rights reserved.
 * Description: head file of async destroy muxer
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_MUXER_ASYNC_H
#define RECORDMNG_MUXER_ASYNC_H

#include "ss_recordmng.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#ifdef RECMNG_SUPPORT_ASYNC_STOP
typedef struct {
    TD_MW_PTR muxerObj;
    OT_RECMNG_MuxerType muxerType;
} RECMNG_MuxerAsyncDestroyInfo;

typedef struct {
    td_u32 muxerCnt;
    td_u32 publishedMuxerCnt;
    RECMNG_MuxerAsyncDestroyInfo muxerInfo[OT_RECMNG_TASK_MAX_FILE_CNT];
} RECMNG_TaskAsyncDestroyInfo;

td_void RECMNG_AddDestroyMuxerInfo(td_handle taskHdl, const RECMNG_MuxerAsyncDestroyInfo *muxerInfo);

td_s32 RECMNG_InitAsyncDestroyMuxer(td_void);

td_void RECMNG_DeinitAsyncDestroyMuxer(td_void);
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_MUXER_ASYNC_H */

