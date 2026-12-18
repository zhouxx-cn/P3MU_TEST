/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2025. All rights reserved.
 * Description: source file of async destroy muxer
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_muxer_async.h"
#include "eventhub.h"
#include "eventhub_events.h"

#ifdef RECMNG_SUPPORT_ASYNC_STOP
typedef struct {
    RECMNG_TaskAsyncDestroyInfo taskInfo[OT_RECMNG_MAX_TASK_CNT];
    pthread_mutex_t muxerInfoMutex;
    pthread_t destroyMuxerThread;
    td_bool isThreadRun;
} RECMNG_AsyncDestroyCtx;

static RECMNG_AsyncDestroyCtx g_asyncDestroyCtx;

td_void RECMNG_AddDestroyMuxerInfo(td_handle taskHdl, const RECMNG_MuxerAsyncDestroyInfo *muxerInfo)
{
    OT_MUTEX_LOCK(g_asyncDestroyCtx.muxerInfoMutex);
    RECMNG_TaskAsyncDestroyInfo *taskInfo = &g_asyncDestroyCtx.taskInfo[taskHdl];
    if (taskInfo->muxerCnt < OT_RECMNG_TASK_MAX_FILE_CNT) {
        taskInfo->muxerInfo[taskInfo->muxerCnt].muxerObj = muxerInfo->muxerObj;
        taskInfo->muxerInfo[taskInfo->muxerCnt].muxerType = muxerInfo->muxerType;
        ++(taskInfo->muxerCnt);

        if (taskInfo->muxerCnt != taskInfo->publishedMuxerCnt) {
            eventhub_event_t event;
            eventhub_event_init(&event, EVENTHUB_EV_RECMNG_MUXER_CNT_CHANGE);
            event.arg1 = taskHdl;
            event.arg2 = taskInfo->muxerCnt;
            td_s32 ret = eventhub_publish(&event);
            if (ret != TD_SUCCESS) {
                MLOGE("Error Code[0x%08X]\n\n", ret);
            }
            MLOGI("Add Muxer[%p], Publish OT_EVENT_RECMNG_MUXER_CNT_CHANGE, arg1[%d], arg2[%d]\n",
                muxerInfo->muxerObj, event.arg1, event.arg2);

            taskInfo->publishedMuxerCnt = taskInfo->muxerCnt;
        }
    } else {
        MLOGE("muxerCnt[%d] reach OT_RECMNG_TASK_MAX_FILE_CNT[%d]\n", taskInfo->muxerCnt, OT_RECMNG_TASK_MAX_FILE_CNT);
    }
    OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
}

static td_void RECMNG_RemoveDestroyMuxerInfo(td_handle taskHdl, td_u32 muxerInfoIdx)
{
    RECMNG_TaskAsyncDestroyInfo *taskInfo;

    if (muxerInfoIdx < g_asyncDestroyCtx.taskInfo[taskHdl].muxerCnt) {
        taskInfo = &g_asyncDestroyCtx.taskInfo[taskHdl];
        for (td_u32 idx = muxerInfoIdx; idx < (taskInfo->muxerCnt - 1); ++idx) {
            taskInfo->muxerInfo[idx].muxerObj = taskInfo->muxerInfo[idx + 1].muxerObj;
            taskInfo->muxerInfo[idx].muxerType = taskInfo->muxerInfo[idx + 1].muxerType;
        }
        --(taskInfo->muxerCnt);
    }
}

static td_u32 RECMNG_GetAllTaskMuxerCnt(td_void)
{
    td_u32 muxerCount = 0;

    for (td_u32 taskIndex = 0; taskIndex < OT_RECMNG_MAX_TASK_CNT; ++taskIndex) {
        muxerCount += g_asyncDestroyCtx.taskInfo[taskIndex].muxerCnt;
    }
    return muxerCount;
}

#if defined(CONFIG_RECORDMNG_MP4)
static td_void RECMNG_AsyncDestroyMp4Muxer(const RECMNG_MuxerAsyncDestroyInfo *muxerInfo)
{
    td_s32 ret;
    td_u32 taskIdx;
    td_u32 fileIdx;
    RECMNG_TaskCtx *taskCtx = TD_NULL;

    ret = RECMNG_GetTaskAndFileIdx(muxerInfo->muxerObj, &taskIdx, &fileIdx);
    if (ret != TD_SUCCESS) { /* muxerObj may has been memseted when destroyTask after asyncStopTask */
        ret = SS_MP4_DestroyAllTracks(muxerInfo->muxerObj, TD_NULL);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_MP4_DestroyAllTracks failed[0x%08x]\n", ret);
        }

        ret = SS_MP4_Destroy(muxerInfo->muxerObj, TD_NULL);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_MP4_Destroy failed[0x%8x]\n", ret);
        }
    } else {
        RECMNG_GetTaskCtx(taskIdx, &taskCtx);
        RECMNG_FileInfo *fileInfo = &taskCtx->fileInfo[fileIdx];
        OT_MUTEX_LOCK(fileInfo->muxerInfo.muxerMutex);

        ret = SS_MP4_DestroyAllTracks(muxerInfo->muxerObj, TD_NULL);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_MP4_DestroyAllTracks failed[0x%08x]\n", ret);
        }

        ret = SS_MP4_Destroy(muxerInfo->muxerObj, TD_NULL);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_MP4_Destroy failed[0x%08x]\n", ret);
        }

        fileInfo->muxerInfo.muxerObj = TD_NULL_PTR;
        OT_MUTEX_UNLOCK(fileInfo->muxerInfo.muxerMutex);
    }
}
#endif

#if defined(CONFIG_RECORDMNG_TS)
static td_void RECMNG_AsyncDestroyTsMuxer(RECMNG_MuxerAsyncDestroyInfo *muxerInfo)
{
    td_s32 ret;
    td_u32 taskIdx;
    td_u32 fileIdx;
    RECMNG_TaskCtx *taskCtx = TD_NULL;

    ret = RECMNG_GetTaskAndFileIdx(muxerInfo->muxerObj, &taskIdx, &fileIdx);
    if (ret != TD_SUCCESS) { /* muxerObj may has been memseted when destroyTask after asyncStopTask */
        ret = SS_TS_DestroyAllStreams(muxerInfo->muxerObj);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_TS_DestroyAllStreams failed[0x%08x]\n", ret);
        }

        ret = SS_TS_Destroy(muxerInfo->muxerObj);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_TS_Destroy failed[0x%08x]x\n", ret);
        }
    } else {
        RECMNG_GetTaskCtx(taskIdx, &taskCtx);
        RECMNG_FileInfo *fileInfo = &taskCtx->fileInfo[fileIdx];
        OT_MUTEX_LOCK(fileInfo->muxerInfo.muxerMutex);

        ret = SS_TS_DestroyAllStreams(muxerInfo->muxerObj);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_TS_DestroyAllStreams failed[0x%08x]\n", ret);
        }

        ret = SS_TS_Destroy(muxerInfo->muxerObj);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_TS_Destroy failed[0x%08x]\n", ret);
        }

        fileInfo->muxerInfo.muxerObj = TD_NULL_PTR;
        OT_MUTEX_UNLOCK(fileInfo->muxerInfo.muxerMutex);
    }
}
#endif

static td_void RECMNG_PublishAsyncDestroyMsg(RECMNG_TaskAsyncDestroyInfo *taskInfo, td_u32 taskIdx)
{
    OT_MUTEX_LOCK(g_asyncDestroyCtx.muxerInfoMutex);
    if (taskInfo->muxerCnt != taskInfo->publishedMuxerCnt) {
        eventhub_event_t event;
        eventhub_event_init(&event, EVENTHUB_EV_RECMNG_MUXER_CNT_CHANGE);
        td_u32 muxerCnt = RECMNG_GetAllTaskMuxerCnt();
        event.arg1 = (muxerCnt == 0 ? OT_RECMNG_MUXER_CNT_TO_ALL_TASKS_IS_ZERO : (td_s32)taskIdx);
        event.arg2 = (muxerCnt == 0 ? 0 : taskInfo->muxerCnt);
        td_s32 ret = eventhub_publish(&event);
        MLOGI("destroy Muxer, Publish OT_EVENT_RECMNG_MUXER_CNT_CHANGE, ret[x%08x], arg1[%d], arg2[%d]\n",
            ret, event.arg1, event.arg2);

        taskInfo->publishedMuxerCnt = taskInfo->muxerCnt;
        OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
        if (muxerCnt == 0) {
            sync();
        }
        return;
    }
    OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
}

static td_void RECMNG_AsyncDestroyMuxer(td_void)
{
    RECMNG_MuxerAsyncDestroyInfo muxerInfo;

    for (td_u32 taskIdx = 0; taskIdx < OT_RECMNG_MAX_TASK_CNT; ++taskIdx) {
        OT_MUTEX_LOCK(g_asyncDestroyCtx.muxerInfoMutex);
        RECMNG_TaskAsyncDestroyInfo *taskInfo = &g_asyncDestroyCtx.taskInfo[taskIdx];
        if (taskInfo->muxerCnt <= 0) {
            OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
            continue;
        }

        muxerInfo = taskInfo->muxerInfo[0];
        RECMNG_RemoveDestroyMuxerInfo(taskIdx, 0);
        OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);

        if ((muxerInfo.muxerObj != TD_NULL_PTR) && (muxerInfo.muxerType != OT_RECMNG_MUXER_BUTT)) {
            switch (muxerInfo.muxerType) {
#if defined(CONFIG_RECORDMNG_MP4)
                case OT_RECMNG_MUXER_MP4: /* fall-through */
                case OT_RECMNG_MUXER_MOV:
                    RECMNG_AsyncDestroyMp4Muxer(&muxerInfo);
                    break;
#endif
#if defined(CONFIG_RECORDMNG_TS)
                case OT_RECMNG_MUXER_TS:
                    RECMNG_AsyncDestroyTsMuxer(&muxerInfo);
                    break;
#endif
                default:
                    break;
            }
        }
        RECMNG_PublishAsyncDestroyMsg(taskInfo, taskIdx);
    }
}

static td_void *RECMNG_DestroyMuxerThread(td_void *data)
{
    prctl(PR_SET_NAME, __FUNCTION__, 0, 0, 0);
    while (g_asyncDestroyCtx.isThreadRun) {
        OT_MUTEX_LOCK(g_asyncDestroyCtx.muxerInfoMutex);
        if (RECMNG_GetAllTaskMuxerCnt() == 0) { /* 0: no muxer that not been destroyed */
            OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
            SS_Usleep(50000); /* 50000: wake up every 50ms */
        } else {
            OT_MUTEX_UNLOCK(g_asyncDestroyCtx.muxerInfoMutex);
            RECMNG_AsyncDestroyMuxer();
        }
    }
    return TD_NULL;
}

td_s32 RECMNG_InitAsyncDestroyMuxer(td_void)
{
    errno_t errCode = memset_s(&g_asyncDestroyCtx, sizeof(RECMNG_AsyncDestroyCtx), 0x0, sizeof(RECMNG_AsyncDestroyCtx));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");

    OT_MUTEX_INIT_LOCK(g_asyncDestroyCtx.muxerInfoMutex);
    g_asyncDestroyCtx.destroyMuxerThread = 0;
    g_asyncDestroyCtx.isThreadRun = TD_TRUE;

    if (pthread_create(&g_asyncDestroyCtx.destroyMuxerThread, TD_NULL, RECMNG_DestroyMuxerThread, TD_NULL) != 0) {
        MLOGE("pthread_create error\n");
        return OT_RECMNG_EINTER;
    }

    return TD_SUCCESS;
}

td_void RECMNG_DeinitAsyncDestroyMuxer(td_void)
{
    g_asyncDestroyCtx.isThreadRun = TD_FALSE;
    pthread_join(g_asyncDestroyCtx.destroyMuxerThread, TD_NULL);
    OT_MUTEX_DESTROY(g_asyncDestroyCtx.muxerInfoMutex);
}

#endif

