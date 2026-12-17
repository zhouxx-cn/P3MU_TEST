/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: source file of context
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_context.h"
#include <pthread.h>
#include "recordmng_muxer_async.h"
#include "securec.h"

static RECMNG_TaskCtx g_recmngTaskCtx[OT_RECMNG_MAX_TASK_CNT];

static td_s32 RECMNG_GetTrackSrcFromStream(RECMNG_StreamInfo *streamInfo, OT_Track_Source_Handle trackSrc,
    RECMNG_TrackSrc **recmngTrackSrc)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(recmngTrackSrc, TD_FAILURE);
    for (td_u32 trackIdx = 0; trackIdx < streamInfo->trackCnt; ++trackIdx) {
        if (trackSrc == &streamInfo->recmngTrackSrc[trackIdx].trackSrc) {
            *recmngTrackSrc = &streamInfo->recmngTrackSrc[trackIdx];
            return TD_SUCCESS;
        }
    }
    return TD_FAILURE;
}

td_s32 RECMNG_GetTrackSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj, RECMNG_TrackSrc **recmngTrackSrc)
{
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    for (td_u32 taskIdx = 0; taskIdx < OT_RECMNG_MAX_TASK_CNT; ++taskIdx) {
        if (recObj == g_recmngTaskCtx[taskIdx].recObj) {
            taskCtx = &g_recmngTaskCtx[taskIdx];
            break;
        }
    }
    OT_APPCOMM_RETURN_IF_PTR_NULL(taskCtx, TD_FAILURE);

    for (td_u32 fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx) {
        for (td_u32 streamIdx = 0; streamIdx < taskCtx->fileInfo[fileIdx].streamCnt; ++streamIdx) {
            RECMNG_StreamInfo *streamInfo = &taskCtx->fileInfo[fileIdx].streamInfo[streamIdx];

            td_s32 ret =  RECMNG_GetTrackSrcFromStream(streamInfo, trackSrc, recmngTrackSrc);
            if (ret == TD_SUCCESS) {
                return TD_SUCCESS;
            }
        }
    }
    MLOGE("GetTrackSrc failed\n");
    return TD_FAILURE;
}

td_s32 RECMNG_GetTaskAndFileIdx(TD_MW_PTR muxerObj, td_u32 *taskIdx, td_u32 *fileIdx)
{
    for (td_u32 i = 0; i < OT_RECMNG_MAX_TASK_CNT; ++i) {
        if (g_recmngTaskCtx[i].isUsed == TD_FALSE) {
            continue;
        }

        for (td_u32 j = 0; j < g_recmngTaskCtx[i].fileCnt; ++j) {
            if (muxerObj == g_recmngTaskCtx[i].fileInfo[j].muxerInfo.muxerObj) {
                *taskIdx = i;
                *fileIdx = j;
                return TD_SUCCESS;
            }
        }
    }
    MLOGW("GetTaskAndFileIdx failed, muxerObj[%p] \n", muxerObj);
    return TD_FAILURE;
}

td_void RECMNG_SetTaskState(td_handle taskHdl, RECMNG_TaskState taskState)
{
    OT_MUTEX_LOCK(g_recmngTaskCtx[taskHdl].stateMutex);
    g_recmngTaskCtx[taskHdl].taskState = taskState;
    OT_MUTEX_UNLOCK(g_recmngTaskCtx[taskHdl].stateMutex);
}

td_void RECMNG_GetTaskCtx(td_handle taskHdl, RECMNG_TaskCtx **taskCtx)
{
    *taskCtx = &g_recmngTaskCtx[taskHdl];
}

td_s32 RECMNG_DestroyMuxer(TD_MW_PTR muxerObj, td_u32 taskIdx, td_u32 fileIdx)
{
    RECMNG_FileInfo *fileInfo = TD_NULL;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskIdx, &taskCtx);
 
    fileInfo = &taskCtx->fileInfo[fileIdx];
    OT_MUTEX_LOCK(fileInfo->muxerInfo.muxerMutex);
 
#ifdef RECMNG_SUPPORT_ASYNC_STOP
    if (fileInfo->muxerInfo.isAsyncFclose == TD_TRUE) {
        fileInfo->muxerInfo.isAsyncFclose = TD_FALSE;
        RECMNG_MuxerAsyncDestroyInfo muxerInfo;
        muxerInfo.muxerObj = muxerObj;
        muxerInfo.muxerType = fileInfo->muxerInfo.muxerType;
        RECMNG_AddDestroyMuxerInfo(taskIdx, &muxerInfo);
        MLOGI("Async destroy Task[%u] File[%u] Muxer[%p] later\n", taskIdx, fileIdx, muxerObj);
        OT_MUTEX_UNLOCK(fileInfo->muxerInfo.muxerMutex);
        return TD_SUCCESS;
    }
#endif
    fileInfo->muxerInfo.muxerObj = TD_NULL;
    OT_MUTEX_UNLOCK(fileInfo->muxerInfo.muxerMutex);
    return TD_FAILURE;
}

td_s32 RECMNG_GetTaskHdl(TD_MW_PTR recObj, td_handle *taskHdl)
{
    for (td_u32 taskIdx = 0; taskIdx < OT_RECMNG_MAX_TASK_CNT; ++taskIdx) {
        if (recObj == g_recmngTaskCtx[taskIdx].recObj) {
            *taskHdl = taskIdx;
            return TD_SUCCESS;
        }
    }
    MLOGE("GetTaskHdl failed, recObj[%p]\n", recObj);
    return TD_FAILURE;
}

td_void RECMNG_InitTaskCtx(RECMNG_TaskCtx *taskCtx)
{
    errno_t errCode = memset_s(taskCtx, sizeof(RECMNG_TaskCtx), 0x0, sizeof(RECMNG_TaskCtx));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");
    OT_MUTEX_INIT_LOCK(taskCtx->stateMutex);
    OT_COND_INIT(taskCtx->recEventCond);
}

td_void RECMNG_DeinitTaskCtx(RECMNG_TaskCtx *taskCtx)
{
    OT_MUTEX_DESTROY(taskCtx->stateMutex);
    OT_COND_DESTROY(taskCtx->recEventCond);
    errno_t errCode = memset_s(taskCtx, sizeof(RECMNG_TaskCtx), 0x0, sizeof(RECMNG_TaskCtx));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");
}

