/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: source file of record manager
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "ss_recordmng.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include "ss_eventhub.h"
#include "ss_appcomm_util.h"
#include "recordmng_muxer_core.h"
#include "recordmng_source.h"
#include "recordmng_define.h"
#include "securec.h"
#if defined(HI3519DV500) || defined(HI3516CV610)
#include "ss_mpi_sys_mem.h"
#endif

/* redefine module name */
#ifdef OT_MODULE
#undef OT_MODULE
#endif
#define OT_MODULE "RecMng"

#define RECMNG_TIMEOUT_WARN 5000
static td_bool g_isRecmngInitialized = TD_FALSE;

/* callback function of recorder_pro */
static td_s32 RECMNG_AllocBuf(td_void *privData, td_u32 bufSize, td_void **virAddr)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(privData, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(virAddr, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE((bufSize != 0), TD_FAILURE);
    MLOGI("alloc bufSize[%u]\n", bufSize);

    td_s32 ret;
    RECMNG_BufAttr *bufAttr = (RECMNG_BufAttr *)(privData);

    switch (bufAttr->bufType)
    {
#if defined(CONFIG_RECMNG_SUPPORT_MMZ) && CONFIG_RECMNG_SUPPORT_MMZ
    /* ThumbCam 移植适配：默认仅 OS 缓冲（无 MMZ 依赖），需要物理连续内存时打开本宏并接入 hi_mpi_sysmem */
    case OT_RECMNG_BUF_TYPE_MMZ:
        ret = ss_mpi_sys_mmz_alloc_cached(&bufAttr->bufInfo.mmzBufInfo.bufPhyAddr, virAddr,
                                          bufAttr->bufInfo.mmzBufInfo.bufName, bufAttr->bufInfo.mmzBufInfo.zoneName,
                                          bufSize);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
#endif

    case OT_RECMNG_BUF_TYPE_OS:
        *virAddr = SS_SafeMalloc(bufSize, TD_FALSE);
        if (*virAddr == TD_NULL)
        {
            MLOGE("SS_SafeMalloc buf failed\n");
            return TD_FAILURE;
        }
        break;

    default:
        MLOGE("invalid bufType[%u]\n", bufAttr->bufType);
        return TD_FAILURE;
    }

    errno_t errCode = memset_s(*virAddr, bufSize, 0x0, bufSize);
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
static td_s32 RECMNG_FreeBuf(td_void *privData, td_u32 bufSize, td_void *virAddr)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(privData, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(virAddr, TD_FAILURE);
    MLOGI("RECMNG_FreeBuf bufSize[%u]\n", bufSize);

    td_s32 ret;
    RECMNG_BufAttr *bufAttr = (RECMNG_BufAttr *)(privData);
    if ((bufAttr->bufType == OT_RECMNG_BUF_TYPE_MMZ) && (bufAttr->bufInfo.mmzBufInfo.bufPhyAddr == 0))
    {
        MLOGE("bufPhyAddr is UL\n");
        return TD_FAILURE;
    }

    switch (bufAttr->bufType)
    {
#if defined(CONFIG_RECMNG_SUPPORT_MMZ) && CONFIG_RECMNG_SUPPORT_MMZ
    case OT_RECMNG_BUF_TYPE_MMZ:
        ret = ss_mpi_sys_mmz_free(bufAttr->bufInfo.mmzBufInfo.bufPhyAddr, virAddr);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
#endif
    case OT_RECMNG_BUF_TYPE_OS:
        OT_APPCOMM_SAFE_FREE(virAddr);
        break;
    default:
        MLOGE("invalid bufType[%u]\n", bufAttr->bufType);
        return TD_FAILURE;
    }
    bufAttr->bufInfo.mmzBufInfo.bufPhyAddr = 0;
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetBufInfo(const OT_RECMNG_BufCfg *bufCfg, RECMNG_BufAttr *bufAttr)
{
    errno_t errCode = memset_s(bufAttr, sizeof(RECMNG_BufAttr), 0x0, sizeof(RECMNG_BufAttr));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");

    bufAttr->bufType = bufCfg->bufType;
    if (bufCfg->bufType == OT_RECMNG_BUF_TYPE_MMZ)
    {
        td_s32 ret;
        ret = snprintf_s(bufAttr->bufInfo.mmzBufInfo.zoneName, OT_APPCOMM_COMM_STR_LEN, OT_APPCOMM_COMM_STR_LEN - 1,
                         "%s", bufCfg->bufCfg.mmzBufCfg.zoneName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");

        ret = snprintf_s(bufAttr->bufInfo.mmzBufInfo.bufName, OT_APPCOMM_COMM_STR_LEN, OT_APPCOMM_COMM_STR_LEN - 1,
                         "%s", bufCfg->bufCfg.mmzBufCfg.bufName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
    }

    return TD_SUCCESS;
}

/* callback function of recorder_pro */
static td_s32 RECMNG_GetFileNames(TD_MW_PTR recObj, td_u32 fileCnt, td_char (*filename)[OT_REC_FILE_NAME_LEN])
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(filename, TD_FAILURE);

    td_s32 ret;
    td_handle taskHandle;
    RECMNG_TaskCtx *taskCtx = TD_NULL;

    ret = RECMNG_GetTaskHdl(recObj, &taskHandle);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    RECMNG_GetTaskCtx(taskHandle, &taskCtx);

    if (taskCtx->getFilename.getFilenameCb == TD_NULL)
    {
        MLOGE("getFilenameCb is TD_NULL\n");
        return TD_FAILURE;
    }

    errno_t errCode = memset_s(&taskCtx->filename, sizeof(OT_RECMNG_Filename), 0x0, sizeof(OT_RECMNG_Filename));
    OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");

    taskCtx->filename.recFileCnt = taskCtx->fileCnt;
    if (taskCtx->thmType == OT_RECMNG_THM_TYPE_INDEPENDENT)
    {
        taskCtx->filename.independentThmCnt = taskCtx->thmAttr.thmCnt;
    }

    ret = taskCtx->getFilename.getFilenameCb(&taskCtx->filename, taskCtx->getFilename.privData);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    td_u32 filenameIdx = 0;
    for (td_u32 fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx)
    {
        for (td_u32 streamIdx = 0; streamIdx < taskCtx->fileInfo[fileIdx].streamCnt; ++streamIdx)
        {
            ret = snprintf_s(filename[filenameIdx], OT_REC_FILE_NAME_LEN, OT_APPCOMM_MAX_FILENAME_LEN - 1, "%s",
                             taskCtx->filename.recFilename[fileIdx]);
            OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
            ++filenameIdx;
        }
        MLOGD("filename[%u]: %s\n", fileIdx, taskCtx->filename.recFilename[fileIdx]);
    }

    for (td_u32 thmIdx = 0; thmIdx < taskCtx->filename.independentThmCnt; ++thmIdx)
    {
        MLOGD("thmFilename[%u]: %s\n", thmIdx, taskCtx->filename.independentThmName[thmIdx]);
    }
    return TD_SUCCESS;
}

#ifdef RECMNG_SUPPORT_ASYNC_STOP
static td_void RECMNG_AsyncStopTask(RECMNG_TaskCtx *taskCtx)
{
    for (td_u32 fileIndex = 0; fileIndex < taskCtx->fileCnt; ++fileIndex)
    {
        OT_MUTEX_LOCK(taskCtx->fileInfo[fileIndex].muxerInfo.muxerMutex);
        if (taskCtx->fileInfo[fileIndex].muxerInfo.muxerObj != TD_NULL_PTR)
        {
            taskCtx->fileInfo[fileIndex].muxerInfo.isAsyncFclose = TD_TRUE;
        }
        else
        {
            MLOGI(GREEN "File[%u] may not create or has been destroyed\n" NONE, fileIndex);
        }
        OT_MUTEX_UNLOCK(taskCtx->fileInfo[fileIndex].muxerInfo.muxerMutex);
    }
}
#endif

static td_s32 RECMNG_StopTask(td_handle taskHdl, td_bool isDropCache, td_bool isSyncStop)
{
    td_s32 ret;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    RECMNG_RETURN_IF_TASK_NOT_CREATE(taskHdl, taskCtx->isUsed);

    OT_MUTEX_LOCK(taskCtx->stateMutex);
    switch (taskCtx->taskState)
    {
    case RECMNG_TASK_STATE_READY:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGD("task[%u] has already stopped\n", taskHdl);
        return TD_SUCCESS;
    case RECMNG_TASK_STATE_STARTING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is starting\n", taskHdl);
        return OT_RECMNG_EBUSY;
    case RECMNG_TASK_STATE_STOPPING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is stopping\n", taskHdl);
        return TD_SUCCESS;
    case RECMNG_TASK_STATE_SPLITTING:
        taskCtx->isAutoStop = TD_FALSE;
        break;
    default:
        break;
    }

    RECMNG_TaskState tmpTaskState = taskCtx->taskState;
    taskCtx->taskState = RECMNG_TASK_STATE_STOPPING;
    OT_MUTEX_UNLOCK(taskCtx->stateMutex);

#ifdef RECMNG_SUPPORT_ASYNC_STOP
    if (isSyncStop == TD_FALSE)
    {
        RECMNG_AsyncStopTask(taskCtx);
    }
#endif

    ret = SS_REC_Stop(taskCtx->recObj, isDropCache);
    if (ret != TD_SUCCESS)
    {
        RECMNG_SetTaskState(taskHdl, tmpTaskState);
        MLOGE(RED "stop rec failed[0x%08x]\n" NONE, ret);
        return ret;
    }
    return TD_SUCCESS;
}

static td_void RECMNG_ProcStartStopEvent(td_handle taskHdl, OT_REC_EVENT_E eventCode, OT_EVENT_S *event)
{
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    switch (eventCode)
    {
    case OT_REC_EVENT_START:
        if (taskCtx->loopMngInfo.isLoop)
        {
            taskCtx->loopMngInfo.queueIdx = 0;
            errno_t errCode =
                memset_s(taskCtx->loopMngInfo.filename, OT_RECMNG_LOOP_MAX_QUEUE_SIZE * OT_APPCOMM_MAX_FILENAME_LEN,
                         0x0, OT_RECMNG_LOOP_MAX_QUEUE_SIZE * OT_APPCOMM_MAX_FILENAME_LEN);
            OT_APPCOMM_LOG_IF_EXPR_FALSE((errCode == EOK), "memset_s");
        }

        OT_MUTEX_LOCK(taskCtx->stateMutex);
        taskCtx->taskState = RECMNG_TASK_STATE_STARTED;
        OT_COND_SIGNAL(taskCtx->recEventCond);
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);

        event->EventID = OT_EVENT_RECMNG_TASK_START;
        break;
    case OT_REC_EVENT_STOP:
        OT_MUTEX_LOCK(taskCtx->stateMutex);
        taskCtx->taskState = RECMNG_TASK_STATE_READY;
        OT_COND_SIGNAL(taskCtx->recEventCond);
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);

        if (taskCtx->isAutoStop == TD_TRUE)
        {
            taskCtx->isAutoStop = TD_FALSE;
            event->EventID = OT_EVENT_RECMNG_TASK_AUTO_STOP;
        }
        else
        {
            event->EventID = OT_EVENT_RECMNG_TASK_STOP;
        }
        break;
    default:
        break;
    }
}

static td_s32 RECMNG_ProcLoopRec(td_u32 fileIdx, RECMNG_TaskCtx *taskCtx, const OT_REC_EVENT_INFO_S *eventInfo)
{
    td_s32 ret;

    if ((!taskCtx->loopMngInfo.isLoop) || (taskCtx->loopMngInfo.fileIdx != fileIdx))
    {
        return TD_SUCCESS;
    }

    /* process loop strategy if loop strategy open and fileIdx is the index used to count */
    if (eventInfo->enEventCode == OT_REC_EVENT_NEW_FILE_BEGIN)
    {
        if (strnlen(taskCtx->loopMngInfo.filename[taskCtx->loopMngInfo.queueIdx], OT_APPCOMM_MAX_FILENAME_LEN - 1) &&
            taskCtx->loopMngInfo.delFileCb)
        {
            ret = taskCtx->loopMngInfo.delFileCb(taskCtx->loopMngInfo.filename[taskCtx->loopMngInfo.queueIdx]);
            if (ret != TD_SUCCESS)
            {
                MLOGE("delete file[%s] failed[0x%08x]\n", taskCtx->loopMngInfo.filename[taskCtx->loopMngInfo.queueIdx],
                      ret);
                return TD_FAILURE;
            }
        }
    }
    else
    {
        ret = snprintf_s(taskCtx->loopMngInfo.filename[taskCtx->loopMngInfo.queueIdx++], OT_APPCOMM_MAX_FILENAME_LEN,
                         OT_APPCOMM_MAX_FILENAME_LEN - 1, "%s", eventInfo->unEventInfo.stFileInfo.aszFileName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");

        taskCtx->loopMngInfo.queueIdx %= taskCtx->loopMngInfo.queueSize;
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_ProcFileEvent(RECMNG_TaskCtx *taskCtx, const OT_REC_EVENT_INFO_S *eventInfo)
{
    if (taskCtx == TD_NULL)
    {
        MLOGE("taskCtx's pointer is TD_NULL\n");
        return TD_FAILURE;
    }

    if (eventInfo == TD_NULL)
    {
        MLOGE("eventInfo's pointer is TD_NULL\n");
        return TD_FAILURE;
    }

    /* find corresponding file index */
    td_u32 fileIdx;
    for (fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx)
    {
        if (strncmp(taskCtx->filename.recFilename[fileIdx], eventInfo->unEventInfo.stFileInfo.aszFileName,
                    OT_APPCOMM_MAX_FILENAME_LEN) == 0)
        {
            MLOGD("fileIdx[%u], filename[%s]\n", fileIdx, eventInfo->unEventInfo.stFileInfo.aszFileName);
            break;
        }
    }
    if (fileIdx >= taskCtx->fileCnt)
    {
        MLOGD("can not find fileIdx, ignore it\n");
        return TD_SUCCESS;
    }

    td_s32 ret = RECMNG_ProcLoopRec(fileIdx, taskCtx, eventInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    if (eventInfo->enEventCode == OT_REC_EVENT_NEW_FILE_BEGIN)
    {
        RECMNG_StartThmSrc(taskCtx);
    }
    else
    {
        RECMNG_StopThmSrc(taskCtx);
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_PreProcFileEvent(td_handle taskHdl, const OT_REC_EVENT_INFO_S *eventInfo, OT_EVENT_S *event)
{
    td_s32 ret;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    switch (eventInfo->enEventCode)
    {
    case OT_REC_EVENT_NEW_FILE_BEGIN:
        ret = RECMNG_ProcFileEvent(taskCtx, eventInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

        event->EventID = OT_EVENT_RECMNG_FILE_BEGIN;
        ret = snprintf_s(event->aszPayload, EVENT_PAYLOAD_LEN, OT_REC_FILE_NAME_LEN - 1, "%s",
                         eventInfo->unEventInfo.stFileInfo.aszFileName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
        break;
    case OT_REC_EVENT_NEW_FILE_END:
        ret = RECMNG_ProcFileEvent(taskCtx, eventInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

        event->EventID = OT_EVENT_RECMNG_FILE_END;
        ret = snprintf_s(event->aszPayload, EVENT_PAYLOAD_LEN, OT_REC_FILE_NAME_LEN - 1, "%s",
                         eventInfo->unEventInfo.stFileInfo.aszFileName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
        break;
    case OT_REC_EVENT_NEW_MANUAL_SPLIT_FILE_END:
        ret = RECMNG_ProcFileEvent(taskCtx, eventInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

        RECMNG_SetTaskState(taskHdl, RECMNG_TASK_STATE_STARTED);
        event->EventID = OT_EVENT_RECMNG_MANUAL_SPLIT_FILE_END;
        ret = snprintf_s(event->aszPayload, EVENT_PAYLOAD_LEN, OT_REC_FILE_NAME_LEN - 1, "%s",
                         eventInfo->unEventInfo.stFileInfo.aszFileName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");

        if (taskCtx->isAutoStop == TD_TRUE)
        {
            ret = RECMNG_StopTask(taskHdl, TD_FALSE, TD_FALSE);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        }
        break;
    default:
        break;
    }
    return TD_SUCCESS;
}

/* callback function of recorder_pro */
static td_s32 RECMNG_PreProcRecEvent(TD_MW_PTR recObj, const OT_REC_EVENT_INFO_S *eventInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(recObj, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(eventInfo, TD_FAILURE);

    td_s32 ret;
    td_handle taskHdl;

    ret = RECMNG_GetTaskHdl(recObj, &taskHdl);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    OT_EVENT_S event = {0};

    MLOGI("TaskHdl[%u], EventCode[%d]\n", taskHdl, eventInfo->enEventCode);
    switch (eventInfo->enEventCode)
    {
    case OT_REC_EVENT_START: /* fall-through */
    case OT_REC_EVENT_STOP:
        RECMNG_ProcStartStopEvent(taskHdl, eventInfo->enEventCode, &event);
        break;
    case OT_REC_EVENT_NEW_FILE_BEGIN: /* fall-through */
    case OT_REC_EVENT_NEW_FILE_END:   /* fall-through */
    case OT_REC_EVENT_NEW_MANUAL_SPLIT_FILE_END:
        ret = RECMNG_PreProcFileEvent(taskHdl, eventInfo, &event);
        OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
        break;
    case OT_REC_EVENT_ERR_CREATE_FILE_FAIL: /* fall-through */
    case OT_REC_EVENT_ERR_WRITE_FILE_FAIL:  /* fall-through */
    case OT_REC_EVENT_ERR_CLOSE_FILE_FAIL:  /* fall-through */
    case OT_REC_EVENT_ERR_READ_DATA_ERROR:  /* fall-through */
    case OT_REC_EVENT_ERR_INTERNAL_OPERATION_FAIL:
        event.EventID = OT_EVENT_RECMNG_ERROR;
        event.s32Result = eventInfo->unEventInfo.stErrorInfo.s32ErrorCode;
        ret = snprintf_s(event.aszPayload, EVENT_PAYLOAD_LEN, OT_REC_FILE_NAME_LEN - 1, "%s",
                         eventInfo->unEventInfo.stErrorInfo.aszFileName);
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE((ret != -1), TD_FAILURE, "snprintf_s");
        break;
    default:
        return TD_SUCCESS;
    }
    event.arg1 = (td_s32)taskHdl;
    ret = SS_EVTHUB_Publish(&event);
    if (ret != TD_SUCCESS)
    {
        MLOGE("Error Code[0x%08X]\n\n", ret);
    }
    MLOGI("TaskHdl[%u], Publish event: id[%u] arg1[%d] arg2[%d] result[%d] payload[%s]\n", taskHdl, event.EventID,
          event.arg1, event.arg2, event.s32Result, event.aszPayload);
    return TD_SUCCESS;
}

static td_s32 RECMNG_WaitState(td_handle taskHdl, RECMNG_TaskState state)
{
    struct timespec beginTime, endTime;

    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    (td_void) clock_gettime(CLOCK_MONOTONIC, &beginTime);

    OT_MUTEX_LOCK(taskCtx->stateMutex);
    if (taskCtx->taskState == state)
    {
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        return TD_SUCCESS;
    }
    OT_COND_TIMEDWAIT(taskCtx->recEventCond, taskCtx->stateMutex, RECMNG_TIMEOUT_USEC);

    if (taskCtx->taskState == state)
    {
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        (td_void) clock_gettime(CLOCK_MONOTONIC, &endTime);
        td_u32 waitTimeMSec =
            ((td_u32)((endTime.tv_sec - beginTime.tv_sec) * RECMNG_SEC_TO_MSEC) +
             (td_u32)(endTime.tv_nsec / RECMNG_MSEC_TO_NSEC) - (td_u32)(beginTime.tv_nsec / RECMNG_MSEC_TO_NSEC));
        if (waitTimeMSec > RECMNG_TIMEOUT_WARN)
        {
            MLOGW("Wait state[%u] duration %ums\n", state, waitTimeMSec);
        }
        return TD_SUCCESS;
    }
    else
    {
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("Wait state[%u] timeout[%dus]\n", state, RECMNG_TIMEOUT_USEC);
        return OT_RECMNG_ETIMEOUT;
    }
}

static td_s32 RECMNG_CheckVencAttr(const OT_RECMNG_TaskAttr *taskAttr)
{
    for (td_u32 fileIdx = 0; fileIdx < taskAttr->fileCnt; ++fileIdx)
    {
        const OT_RECMNG_FileDataSrc *dataSource = &taskAttr->fileAttr[fileIdx].dataSrc;

        td_u32 vencIdx;
        td_u32 vencCnt = 0;
        if ((dataSource->vencCnt == 0) || (dataSource->vencCnt > OT_RECMNG_FILE_MAX_VIDEO_TRACK_CNT))
        {
            MLOGE("File[%u]'s VencCnt[%u] out of rang\n", fileIdx, dataSource->vencCnt);
            return OT_RECMNG_EINVAL;
        }

        for (vencIdx = 0; vencIdx < dataSource->vencCnt; ++vencIdx)
        {
            if (dataSource->vencHdl[vencIdx] == (td_handle)OT_INVALID_HANDLE)
            {
                continue;
            }

            if (dataSource->bufferTimeMsec[vencIdx] == 0)
            {
                MLOGE("File[%u]'s bufferTimeMsec[%u] is 0\n", fileIdx, vencIdx);
                return OT_RECMNG_EINVAL;
            }
            ++vencCnt;
        }
        if (dataSource->vencCnt != vencCnt)
        {
            MLOGE("File[%u]'s VencCnt[%u] is not right\n", fileIdx, dataSource->vencCnt);
            return OT_RECMNG_EINVAL;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_CheckAencAttr(const OT_RECMNG_TaskAttr *taskAttr)
{
    for (td_u32 fileIdx = 0; fileIdx < taskAttr->fileCnt; ++fileIdx)
    {
        const OT_RECMNG_FileDataSrc *dataSource = &taskAttr->fileAttr[fileIdx].dataSrc;

        td_u32 aencIdx;
        td_u32 aencCnt = 0;
        if (dataSource->aencCnt > OT_RECMNG_FILE_MAX_AUDIO_TRACK_CNT)
        {
            MLOGE("File[%u]'s AencCnt[%u] out of rang\n", fileIdx, dataSource->aencCnt);
            return OT_RECMNG_EINVAL;
        }

        for (aencIdx = 0; aencIdx < dataSource->aencCnt; ++aencIdx)
        {
            if (dataSource->aencHdl[aencIdx] != (td_handle)OT_INVALID_HANDLE)
            {
                ++aencCnt;
            }
        }
        if (dataSource->aencCnt != aencCnt)
        {
            MLOGE("File[%u]'s AencCnt[%u] is not right\n", fileIdx, dataSource->aencCnt);
            return OT_RECMNG_EINVAL;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_CheckPrivateAttr(const OT_RECMNG_TaskAttr *taskAttr)
{
    for (td_u32 fileIdx = 0; fileIdx < taskAttr->fileCnt; ++fileIdx)
    {
        const OT_RECMNG_FileDataSrc *dataSource = &taskAttr->fileAttr[fileIdx].dataSrc;

        td_u32 privDataIdx;
        td_u32 privDataCnt = 0;
        if (dataSource->privDataCnt > OT_RECMNG_FILE_MAX_PRIV_DATA_TRACK_CNT)
        {
            MLOGE("File[%u]'s PrivDataCnt[%u] out of rang\n", fileIdx, dataSource->privDataCnt);
            return OT_RECMNG_EINVAL;
        }
        for (privDataIdx = 0; privDataIdx < dataSource->privDataCnt; ++privDataIdx)
        {
            if (dataSource->privDataHdl[privDataIdx] != (td_handle)OT_INVALID_HANDLE)
            {
                ++privDataCnt;
            }
        }
        if (dataSource->privDataCnt != privDataCnt)
        {
            MLOGE("File[%u]'s PrivDataCnt[%u] is not right\n", fileIdx, dataSource->privDataCnt);
            return OT_RECMNG_EINVAL;
        }

        OT_RECMNG_MediaOps *mediaOps = TD_NULL;
        RECMNG_GetMediaOps(&mediaOps);
        if ((dataSource->privDataCnt > 0) &&
            ((mediaOps->startPrivDataCb == TD_NULL) || (mediaOps->stopPrivDataCb == TD_NULL) ||
             (mediaOps->getPrivDataInfoCb == TD_NULL)))
        {
            MLOGE("The callback function of private data is TD_NULL\n");
            return OT_RECMNG_EINVAL;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_CheckInputAttr(const OT_RECMNG_TaskAttr *taskAttr, td_handle *taskHdl)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(taskHdl, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(taskAttr, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(taskAttr->getFilename.getFilenameCb, OT_RECMNG_EINVAL);

    if (!OT_APPCOMM_CHECK_RANGE(taskAttr->fileCnt, OT_RECMNG_TASK_MIN_FILE_CNT, OT_RECMNG_TASK_MAX_FILE_CNT))
    {
        MLOGE("Invalid file count[%u]\n", taskAttr->fileCnt);
        return OT_RECMNG_EINVAL;
    }

    if (taskAttr->thmType == OT_RECMNG_THM_TYPE_INDEPENDENT)
    {
        if (taskAttr->thmAttr.thmCnt > OT_RECMNG_TASK_MAX_FILE_CNT)
        {
            MLOGE("Thumbnail count[%u] out of rang[0, %d]", taskAttr->thmAttr.thmCnt, OT_RECMNG_TASK_MAX_FILE_CNT);
            return OT_RECMNG_EINVAL;
        }
    }

    if (taskAttr->loopAttr.isLoop)
    {
        if ((taskAttr->loopAttr.queueSize < OT_RECMNG_LOOP_MIN_QUEUE_SIZE) ||
            (taskAttr->loopAttr.queueSize > OT_RECMNG_LOOP_MAX_QUEUE_SIZE))
        {
            MLOGE("queueSize[%u] invalid, range[%d, %d]\n", taskAttr->loopAttr.queueSize, OT_RECMNG_LOOP_MIN_QUEUE_SIZE,
                  OT_RECMNG_LOOP_MAX_QUEUE_SIZE);
            return OT_RECMNG_EINVAL;
        }
        if (taskAttr->loopAttr.fileIdx >= taskAttr->fileCnt)
        {
            MLOGE("fileIdx[%u] beyond fileCnt[%u]\n", taskAttr->loopAttr.fileIdx, taskAttr->fileCnt);
            return OT_RECMNG_EINVAL;
        }
    }

    td_s32 ret;
    ret = RECMNG_CheckVencAttr(taskAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    ret = RECMNG_CheckAencAttr(taskAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    ret = RECMNG_CheckPrivateAttr(taskAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

static td_s32 RECMNG_GetAvailableTaskCtx(RECMNG_TaskCtx **taskCtx, td_handle *taskHdl)
{
    td_u32 taskIdx;

    for (taskIdx = 0; taskIdx < OT_RECMNG_MAX_TASK_CNT; ++taskIdx)
    {
        RECMNG_GetTaskCtx(taskIdx, taskCtx);

        if (*taskCtx == TD_NULL)
        {
            MLOGE("taskCtx is TD_NULL\n");
            continue;
        }

        if (!(*taskCtx)->isUsed)
        {
            *taskHdl = taskIdx;
            return TD_SUCCESS;
        }
    }
    MLOGE("beyond maximum task\n");
    return OT_RECMNG_EMAXTASK;
}

static td_s32 RECMNG_GetFrameRateAttr(const OT_RECMNG_TaskAttr *taskAttr, td_u32 fileIdx, RECMNG_StreamInfo *streamInfo)
{
    OT_Track_VideoSourceInfo_S *videoSrcInfo =
        &streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.unTrackSourceAttr.stVideoInfo;

    if (taskAttr->fileAttr[fileIdx].playFps > 0)
    {
        if (taskAttr->recType == OT_REC_TYPE_LAPSE)
        {
            videoSrcInfo->fSpeed = (td_float)taskAttr->fileAttr[fileIdx].playFps *
                                   taskAttr->recAttr.lapseAttr.u32IntervalMs / RECMNG_SEC_TO_MSEC;

            if (taskAttr->recAttr.lapseAttr.u32IntervalMs <= 64000)
            { /* 64000: 64s, fractional frame rate */
                videoSrcInfo->u32BitRate *= videoSrcInfo->fSpeed;
            }

            videoSrcInfo->frameRate = (td_u32)taskAttr->fileAttr[fileIdx].playFps;
        }
        else
        { /* normal record */
            /* whether insert frame */
            if ((td_u32)taskAttr->fileAttr[fileIdx].playFps > videoSrcInfo->frameRate)
            {
                streamInfo->recmngTrackSrc[streamInfo->trackCnt].vencFrameRate = (td_u32)videoSrcInfo->frameRate;
                streamInfo->recmngTrackSrc[streamInfo->trackCnt].playFps = (td_u32)taskAttr->fileAttr[fileIdx].playFps;
                streamInfo->recmngTrackSrc[streamInfo->trackCnt].isInsertFrame = TD_TRUE;

                videoSrcInfo->fSpeed = 1;
                videoSrcInfo->u32Gop = (td_u32)taskAttr->fileAttr[fileIdx].playFps;
                videoSrcInfo->frameRate = (td_u32)taskAttr->fileAttr[fileIdx].playFps;
            }
            else
            {
                videoSrcInfo->fSpeed = (td_float)taskAttr->fileAttr[fileIdx].playFps /
                                       videoSrcInfo->frameRate; /* from its context, videoSrcInfo->u32FrameRate > 0 */

                streamInfo->recmngTrackSrc[streamInfo->trackCnt].isInsertFrame = TD_FALSE;
            }
        }
        MLOGD("vencFrameRate[%f], playFrameRate[%d], fspeed[%f]\n", videoSrcInfo->frameRate,
              taskAttr->fileAttr[fileIdx].playFps, videoSrcInfo->fSpeed);
    }
    else if (taskAttr->recType == OT_REC_TYPE_LAPSE)
    {
        MLOGE("play fps must be assigned in lapse record\n");
        return OT_RECMNG_EINVAL;
    }
    streamInfo->trackCnt++;
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetVideoTrackAttr(TD_MW_PTR *recObj, td_handle vencHdl, RECMNG_StreamInfo *streamInfo)
{
    td_s32 ret;
    OT_Track_Source_S *trackSrc = &streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc;
    trackSrc->s32PrivateHandle = vencHdl;
    trackSrc->pfnSourceStart = RECMNG_StartVideoSrc;
    trackSrc->pfnSourceStop = RECMNG_StopVideoSrc;
    trackSrc->enTrackType = OT_TRACK_SOURCE_TYPE_VIDEO;

    ret = RECMNG_GetVideoInfo(vencHdl, &trackSrc->unTrackSourceAttr.stVideoInfo);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

    streamInfo->recmngTrackSrc[streamInfo->trackCnt].recObj = recObj;

    return TD_SUCCESS;
}

static td_s32 RECMNG_GetAudioTrackAttr(TD_MW_PTR *recObj, td_u32 streamIdx, const OT_RECMNG_FileDataSrc *dataSrc,
                                       RECMNG_StreamInfo *streamInfo)
{
    td_s32 ret;

    for (td_u32 aencIdx = 0; aencIdx < dataSrc->aencCnt; ++aencIdx)
    {
        /*
         * add audio track in descending order.
         * if you want to add audio track in ascending order.
         * you should  change "(vencCnt - 1 - streamIdx == aencIdx)" to "(streamIdx == aencIdx)"
         */
        if ((dataSrc->vencCnt - 1 - streamIdx == aencIdx) &&
            (dataSrc->aencHdl[aencIdx] != (td_handle)OT_INVALID_HANDLE) &&
            (streamInfo->trackCnt < RECMNG_STREAM_MAX_TRACK_CNT))
        {
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.s32PrivateHandle = dataSrc->aencHdl[aencIdx];
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.pfnSourceStart = RECMNG_StartAudioSrc;
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.pfnSourceStop = RECMNG_StopAudioSrc;
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.enTrackType = OT_TRACK_SOURCE_TYPE_AUDIO;

            /* Audio Information */
            ret = RECMNG_GetAudioInfo(
                dataSrc->aencHdl[aencIdx],
                &streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.unTrackSourceAttr.stAudioInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

            streamInfo->recmngTrackSrc[streamInfo->trackCnt].recObj = recObj;
            streamInfo->trackCnt++;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetPrivDataTrackAttr(TD_MW_PTR *recObj, td_u32 streamIdx, const OT_RECMNG_FileDataSrc *dataSource,
                                          RECMNG_StreamInfo *streamInfo)
{
    td_s32 ret;

    for (td_u32 privDataIdx = 0; privDataIdx < dataSource->privDataCnt; ++privDataIdx)
    {
        /*
         * add private data track in descending order.
         * if you want to add private data track in ascending order.
         * you should  change "(vencCnt - 1 - streamIdx == privDataIdx)" to "(streamIdx == privDataIdx)"
         */
        if ((dataSource->vencCnt - 1 - streamIdx == privDataIdx) &&
            (dataSource->privDataHdl[privDataIdx] != (td_handle)OT_INVALID_HANDLE) &&
            (streamInfo->trackCnt < RECMNG_STREAM_MAX_TRACK_CNT))
        {
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.s32PrivateHandle =
                dataSource->privDataHdl[privDataIdx];
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.pfnSourceStart = RECMNG_StartPrivDataSrc;
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.pfnSourceStop = RECMNG_StopPrivDataSrc;
            streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.enTrackType = OT_TRACK_SOURCE_TYPE_PRIV;

            ret = RECMNG_GetPrivDataInfo(
                dataSource->privDataHdl[privDataIdx],
                &streamInfo->recmngTrackSrc[streamInfo->trackCnt].trackSrc.unTrackSourceAttr.stPrivInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

            streamInfo->recmngTrackSrc[streamInfo->trackCnt].recObj = recObj;
            streamInfo->trackCnt++;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetRecMngFileAttr(const OT_RECMNG_TaskAttr *taskAttr, RECMNG_TaskCtx *taskCtx)
{
    td_s32 ret;
    RECMNG_FileInfo *fileInfo;
    RECMNG_StreamInfo *streamInfo;

    taskCtx->streamCnt = 0;
    taskCtx->fileCnt = taskAttr->fileCnt;

    for (td_u32 fileIdx = 0; fileIdx < taskAttr->fileCnt; ++fileIdx)
    {
        MLOGI("file[%u] vencCnt[%u] aencCnt[%u] privDataCnt[%u]\n", fileIdx,
              taskAttr->fileAttr[fileIdx].dataSrc.vencCnt, taskAttr->fileAttr[fileIdx].dataSrc.aencCnt,
              taskAttr->fileAttr[fileIdx].dataSrc.privDataCnt);
        fileInfo = &taskCtx->fileInfo[fileIdx];

        ret = RECMNG_GetMuxerConfig(&taskAttr->fileAttr[fileIdx].muxerCfg, &fileInfo->muxerInfo);
        OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

        td_u32 streamCnt = taskAttr->fileAttr[fileIdx].dataSrc.vencCnt;
        for (td_u32 streamIdx = 0; streamIdx < streamCnt; ++streamIdx)
        {
            streamInfo = &fileInfo->streamInfo[streamIdx];
            const OT_RECMNG_FileDataSrc *dataSource = &taskAttr->fileAttr[fileIdx].dataSrc;

            ret = RECMNG_GetVideoTrackAttr(&taskCtx->recObj, dataSource->vencHdl[streamIdx], streamInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
            ret = RECMNG_GetFrameRateAttr(taskAttr, fileIdx, streamInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

            ret = RECMNG_GetAudioTrackAttr(&taskCtx->recObj, streamIdx, dataSource, streamInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
            ret = RECMNG_GetPrivDataTrackAttr(&taskCtx->recObj, streamIdx, dataSource, streamInfo);
            OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

            ret = RECMNG_GetBufInfo(&taskAttr->fileAttr[fileIdx].bufCfg[streamIdx], &streamInfo->bufAttr);
            OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);

            ++(taskCtx->streamCnt);
            MLOGI("file[%u] stream[%u], trackCount[%u]\n", fileIdx, streamIdx, streamInfo->trackCnt);
        }

        fileInfo->streamCnt = streamCnt;

        if (taskAttr->thmType == OT_RECMNG_THM_TYPE_EMBEDDED)
        {
            fileInfo->embeddedThmHdl = taskAttr->fileAttr[fileIdx].dataSrc.embeddedThmHdl;
            MLOGD("FileIdx[%u] embeddedThmHdl[%u]\n", fileIdx, taskAttr->fileAttr[fileIdx].dataSrc.embeddedThmHdl);
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetRecMngTaskCtx(const OT_RECMNG_TaskAttr *taskAttr, RECMNG_TaskCtx *taskCtx)
{
    /* get filename callback configure */
    taskCtx->getFilename.getFilenameCb = taskAttr->getFilename.getFilenameCb;
    taskCtx->getFilename.privData = taskAttr->getFilename.privData;

    /* thm configure */
    taskCtx->thmType = taskAttr->thmType;
    if (taskAttr->thmType == OT_RECMNG_THM_TYPE_INDEPENDENT)
    {
        taskCtx->thmAttr.thmCnt = taskAttr->thmAttr.thmCnt;
        for (td_u32 thmIdx = 0; thmIdx < taskAttr->thmAttr.thmCnt; ++thmIdx)
        {
            taskCtx->thmAttr.thmHdl[thmIdx] = taskAttr->thmAttr.thmHdl[thmIdx];
        }
    }

    /* loop strategy */
    taskCtx->loopMngInfo.isLoop = taskAttr->loopAttr.isLoop;
    if (taskAttr->loopAttr.isLoop)
    {
        taskCtx->loopMngInfo.queueSize = taskAttr->loopAttr.queueSize;
        taskCtx->loopMngInfo.fileIdx = taskAttr->loopAttr.fileIdx;
        taskCtx->loopMngInfo.delFileCb = taskAttr->loopAttr.delFileCb;
    }
    MLOGD("bLoop[%d] queueSize[%u] fileIdx[%u]\n", taskCtx->loopMngInfo.isLoop, taskCtx->loopMngInfo.queueSize,
          taskCtx->loopMngInfo.fileIdx);

    td_u32 fileIdx;

    for (fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx)
    {
        OT_MUTEX_INIT_LOCK(taskCtx->fileInfo[fileIdx].muxerInfo.muxerMutex);
    }
    td_s32 ret = RECMNG_GetRecMngFileAttr(taskAttr, taskCtx);
    if (ret != TD_SUCCESS)
    {
        MLOGE("RECMNG_GetRecMngFileAttr error\n");
        for (fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx)
        {
            OT_MUTEX_DESTROY(taskCtx->fileInfo[fileIdx].muxerInfo.muxerMutex);
        }
        return ret;
    }

    return TD_SUCCESS;
}

static td_void RECMNG_GetRecTrackSrc(OT_RECMNG_FileDataSrc *dataSource, RECMNG_StreamInfo *streamInfo, td_u32 streamIdx,
                                     OT_REC_ATTR_S *recAttr)
{
    td_u32 trackCnt = 0;

    recAttr->astStreamAttr[recAttr->u32StreamCnt].aHTrackSrcHandle[trackCnt] =
        &streamInfo->recmngTrackSrc[trackCnt].trackSrc;
    recAttr->astStreamAttr[recAttr->u32StreamCnt].bufferTimeMSec = dataSource->bufferTimeMsec[streamIdx];
    trackCnt++;

    for (td_u32 aencIdx = 0; (aencIdx < dataSource->aencCnt) && (trackCnt < RECMNG_STREAM_MAX_TRACK_CNT); ++aencIdx)
    {
        /*
         * add audio track in descending order.
         * if you want to add audio track in ascending order.
         * you should  change "(vencCnt - 1 - streamIdx == aencIdx)" to "(streamIdx == aencIdx)"
         */
        if ((dataSource->vencCnt - 1 - streamIdx == aencIdx) &&
            (dataSource->aencHdl[aencIdx] != (td_handle)OT_INVALID_HANDLE) &&
            (recAttr->u32StreamCnt < OT_REC_STREAM_MAX_CNT))
        {
            recAttr->astStreamAttr[recAttr->u32StreamCnt].aHTrackSrcHandle[trackCnt] =
                &streamInfo->recmngTrackSrc[trackCnt].trackSrc;
            trackCnt++;
        }
    }
    td_u32 privDataIdx = 0;
    for (; (privDataIdx < dataSource->privDataCnt) && (trackCnt < RECMNG_STREAM_MAX_TRACK_CNT); ++privDataIdx)
    {
        /*
         * add private data track in descending order.
         * if you want to add private data track in ascending order,
         * you should  change "(vencCnt - 1 - streamIdx == privDataIdx)" to "(streamIdx == privDataIdx)"
         */
        if ((dataSource->vencCnt - 1 - streamIdx == privDataIdx) &&
            (dataSource->privDataHdl[privDataIdx] != (td_handle)OT_INVALID_HANDLE) &&
            (recAttr->u32StreamCnt < OT_REC_STREAM_MAX_CNT))
        {
            recAttr->astStreamAttr[recAttr->u32StreamCnt].aHTrackSrcHandle[trackCnt] =
                &streamInfo->recmngTrackSrc[trackCnt].trackSrc;
            trackCnt++;
        }
    }
}

static td_s32 RECMNG_GetRecStreamAttr(OT_RECMNG_TaskAttr *taskAttr, RECMNG_TaskCtx *taskCtx, OT_REC_ATTR_S *recAttr)
{
    for (td_u32 fileIdx = 0; fileIdx < taskAttr->fileCnt; ++fileIdx)
    {
        RECMNG_FileInfo *fileInfo = &taskCtx->fileInfo[fileIdx];
        OT_RECMNG_FileDataSrc *dataSource = &taskAttr->fileAttr[fileIdx].dataSrc;

        for (td_u32 streamIdx = 0; streamIdx < dataSource->vencCnt; ++streamIdx)
        {
            RECMNG_StreamInfo *streamInfo = &fileInfo->streamInfo[streamIdx];

            RECMNG_GetRecTrackSrc(dataSource, streamInfo, streamIdx, recAttr);
            if (recAttr->u32StreamCnt >= OT_REC_STREAM_MAX_CNT)
            {
                MLOGE("illegal value, recAttr->u32StreamCnt = %u\n", recAttr->u32StreamCnt);
                return TD_FAILURE;
            }
            td_s32 ret = RECMNG_GetMuxerOps(taskAttr->fileAttr[fileIdx].muxerCfg.muxerType,
                                            (streamIdx == 0) ? TD_TRUE : TD_FALSE,
                                            &recAttr->astStreamAttr[recAttr->u32StreamCnt].stMuxerOps);
            OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);
            recAttr->astStreamAttr[recAttr->u32StreamCnt].stMuxerOps.pMuxerCfg = (td_void *)(&fileInfo->muxerInfo);

            recAttr->astStreamAttr[recAttr->u32StreamCnt].stBufOps.pfnBufAlloc = RECMNG_AllocBuf;
            recAttr->astStreamAttr[recAttr->u32StreamCnt].stBufOps.pfnBufFree = RECMNG_FreeBuf;
            recAttr->astStreamAttr[recAttr->u32StreamCnt].stBufOps.pBufArg = (td_void *)(&streamInfo->bufAttr);

            recAttr->astStreamAttr[recAttr->u32StreamCnt].u32TrackCnt = streamInfo->trackCnt;
            recAttr->u32StreamCnt++;
        }
    }
    return TD_SUCCESS;
}

static td_s32 RECMNG_GetRecAttr(OT_RECMNG_TaskAttr *taskAttr, RECMNG_TaskCtx *taskCtx, OT_REC_ATTR_S *recAttr)
{
    recAttr->enRecType = taskAttr->recType;
    if (taskAttr->recType == OT_REC_TYPE_LAPSE)
    {
        recAttr->unRecAttr.stLapseRecAttr.u32IntervalMs = taskAttr->recAttr.lapseAttr.u32IntervalMs;
    }
    MLOGD("record type[%d]\n", taskAttr->recType);

    /* split attribute */
    recAttr->stSplitAttr.enSplitType = taskAttr->splitAttr.enSplitType;
    recAttr->stSplitAttr.u32SplitTimeLenSec = taskAttr->splitAttr.u32SplitTimeLenSec;
    recAttr->stSplitAttr.maxFileSizeGB = 4; /* 4 : the max file size  is 4G  */
    MLOGD("splitType[%d], timelen[%us]\n", taskAttr->splitAttr.enSplitType, taskAttr->splitAttr.u32SplitTimeLenSec);

    recAttr->stRecCallbacks.pfnRequestFileNames = RECMNG_GetFileNames;

    /* buffer configure */
    recAttr->u32PreRecTimeSec = taskAttr->preRecTimeSec;

    td_s32 ret = RECMNG_GetRecStreamAttr(taskAttr, taskCtx, recAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_CreateTask(OT_RECMNG_TaskAttr *taskAttr, td_handle *taskHdl)
{
    MLOGI(GREEN "CreateTask\n" NONE);
    RECMNG_RETURN_IF_NOT_INIT();

    td_s32 ret;
    ret = RECMNG_CheckInputAttr(taskAttr, taskHdl);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    RECMNG_TaskCtx *taskCtx = TD_NULL;
    ret = RECMNG_GetAvailableTaskCtx(&taskCtx, taskHdl);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    RECMNG_InitTaskCtx(taskCtx);

    ret = RECMNG_GetRecMngTaskCtx(taskAttr, taskCtx);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    OT_REC_ATTR_S recAttr = {0};

    ret = RECMNG_GetRecAttr(taskAttr, taskCtx, &recAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    ret = SS_REC_Create(&recAttr, &taskCtx->recObj);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);
    RECMNG_SetTaskState(*taskHdl, RECMNG_TASK_STATE_READY);
    ret = SS_REC_RegisterEventCallback(taskCtx->recObj, RECMNG_PreProcRecEvent);
    OT_APPCOMM_RETURN_IF_FAIL(ret, TD_FAILURE);
    taskCtx->isUsed = TD_TRUE;

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_DestroyTask(td_handle taskHdl)
{
    RECMNG_RETURN_IF_NOT_INIT();
    RECMNG_RETURN_IF_TASK_HDL_INVALID(taskHdl);
    MLOGI(GREEN "DestroyTask[%u]\n" NONE, taskHdl);

    td_s32 ret;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    RECMNG_RETURN_IF_TASK_NOT_CREATE(taskHdl, taskCtx->isUsed);

    OT_MUTEX_LOCK(taskCtx->stateMutex);
    switch (taskCtx->taskState)
    {
    case RECMNG_TASK_STATE_READY:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        break;
    default:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is busy\n", taskHdl);
        return OT_RECMNG_EBUSY;
    }

    ret = SS_REC_Destroy(taskCtx->recObj);
    if (ret != TD_SUCCESS)
    {
        MLOGE("DestroyTask[%u] failed[0x%08X]\n", taskHdl, ret);
        return TD_FAILURE;
    }

    for (td_u32 fileIdx = 0; fileIdx < taskCtx->fileCnt; ++fileIdx)
    {
        OT_MUTEX_DESTROY(taskCtx->fileInfo[fileIdx].muxerInfo.muxerMutex);
    }

    RECMNG_DeinitTaskCtx(taskCtx);
    RECMNG_SetTaskState(taskHdl, RECMNG_TASK_STATE_BUTT);

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_StartTask(td_handle taskHdl)
{
    RECMNG_RETURN_IF_NOT_INIT();
    RECMNG_RETURN_IF_TASK_HDL_INVALID(taskHdl);
    MLOGI(GREEN "StartTask[%u]\n" NONE, taskHdl);

    td_s32 ret;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    RECMNG_RETURN_IF_TASK_NOT_CREATE(taskHdl, taskCtx->isUsed);

    OT_MUTEX_LOCK(taskCtx->stateMutex);
    switch (taskCtx->taskState)
    {
    case RECMNG_TASK_STATE_STARTING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is starting\n", taskHdl);
        return OT_RECMNG_EBUSY;
    case RECMNG_TASK_STATE_STOPPING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is stopping\n", taskHdl);
        return OT_RECMNG_EBUSY;
    case RECMNG_TASK_STATE_SPLITTING: /* fall-through */
    case RECMNG_TASK_STATE_STARTED:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGD("task[%u] has been started\n", taskHdl);
        return TD_SUCCESS;
    default:
        break;
    }
    taskCtx->taskState = RECMNG_TASK_STATE_STARTING;
    OT_MUTEX_UNLOCK(taskCtx->stateMutex);

    ret = SS_REC_Start(taskCtx->recObj);
    if (ret != TD_SUCCESS)
    {
        RECMNG_SetTaskState(taskHdl, RECMNG_TASK_STATE_READY);
        MLOGE(RED "start rec failed[0x%08x]\n" NONE, ret);
        return ret;
    }

    ret = RECMNG_WaitState(taskHdl, RECMNG_TASK_STATE_STARTED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_StopTask(td_handle taskHdl, td_bool isDropCache, td_bool isSyncStop)
{
    RECMNG_RETURN_IF_NOT_INIT();
    RECMNG_RETURN_IF_TASK_HDL_INVALID(taskHdl);
    MLOGI(GREEN "StopTask[%u] isDropCache[%d] isSyncStop[%d]\n" NONE, taskHdl, isDropCache, isSyncStop);

    td_s32 ret;

    ret = RECMNG_StopTask(taskHdl, isDropCache, isSyncStop);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    ret = RECMNG_WaitState(taskHdl, RECMNG_TASK_STATE_READY);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_ManualSplit(td_handle taskHdl, OT_REC_MANUAL_SPLIT_ATTR_S *manualSplitAttr, td_bool isAutoStop)
{
    RECMNG_RETURN_IF_NOT_INIT();
    RECMNG_RETURN_IF_TASK_HDL_INVALID(taskHdl);
    OT_APPCOMM_RETURN_IF_PTR_NULL(manualSplitAttr, OT_RECMNG_EINVAL);
    MLOGI(GREEN "ManualSplit[%u] isAutoStop[%d]\n" NONE, taskHdl, isAutoStop);

    td_s32 ret;
    RECMNG_TaskCtx *taskCtx = TD_NULL;
    RECMNG_GetTaskCtx(taskHdl, &taskCtx);

    RECMNG_RETURN_IF_TASK_NOT_CREATE(taskHdl, taskCtx->isUsed);

    OT_MUTEX_LOCK(taskCtx->stateMutex);
    switch (taskCtx->taskState)
    {
    case RECMNG_TASK_STATE_READY: /* fall-through */
    case RECMNG_TASK_STATE_STARTING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] has not been started\n", taskHdl);
        return OT_RECMNG_ETASK_NOT_STARTED;
    case RECMNG_TASK_STATE_STOPPING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGE("task[%u] is stopping\n", taskHdl);
        return OT_RECMNG_EBUSY;
    case RECMNG_TASK_STATE_SPLITTING:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        MLOGW("task[%u] is splitting\n", taskHdl);
        return OT_RECMNG_ESPLITTING;
    default:
        OT_MUTEX_UNLOCK(taskCtx->stateMutex);
        break;
    }

    ret = SS_REC_ManualSplit(taskCtx->recObj, manualSplitAttr);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    RECMNG_SetTaskState(taskHdl, RECMNG_TASK_STATE_SPLITTING);
    taskCtx->isAutoStop = isAutoStop;

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_WritePrivData(td_handle privDataHdl, const OT_RECMNG_PrivData *privData, td_void *invokeData)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(privData, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(privData->dataBuffer, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(invokeData, OT_RECMNG_EINVAL);

    RECMNG_RETURN_IF_NOT_INIT();

    td_s32 ret;
    OT_REC_FRAME_DATA_S frameData;
    frameData.u64TimeStamp = privData->timeStamp;
    frameData.apu8SliceAddr[0] = privData->dataBuffer;
    frameData.au32SliceLen[0] = privData->dataLength;
    frameData.bKeyFrameFlag = TD_FALSE;
    frameData.u32SliceCnt = RECMNG_PRIV_DATA_SLICE_COUNT;

    RECMNG_TrackSrc *recmngTrackSrc = (RECMNG_TrackSrc *)(invokeData);
    OT_APPCOMM_RETURN_IF_PTR_NULL(recmngTrackSrc->recObj, OT_RECMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(*recmngTrackSrc->recObj, OT_RECMNG_EINVAL);

    ret = SS_REC_WriteData(*recmngTrackSrc->recObj, &recmngTrackSrc->trackSrc, &frameData);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_Init(const OT_RECMNG_MediaOps *mediaOps)
{
    MLOGI(GREEN "InitRecMng\n" NONE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(mediaOps, OT_RECMNG_EINVAL);

    if (g_isRecmngInitialized)
    {
        MLOGE("Recmng has been initialized\n");
        return OT_RECMNG_EINITIALIZED;
    }

    td_s32 ret = RECMNG_InitMediaOps(mediaOps);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    RECMNG_InitMuxerCore();

    g_isRecmngInitialized = TD_TRUE;

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_Deinit(td_void)
{
    MLOGI(GREEN "DeinitRecMng\n" NONE);
    RECMNG_RETURN_IF_NOT_INIT();

    td_s32 taskIdx;
    td_s32 ret;
    for (taskIdx = 0; taskIdx < OT_RECMNG_MAX_TASK_CNT; ++taskIdx)
    {
        RECMNG_TaskCtx *taskCtx = TD_NULL;
        RECMNG_GetTaskCtx(taskIdx, &taskCtx);

        if (taskCtx->isUsed)
        {
            ret = SS_RECMNG_DestroyTask(taskIdx);
            if (ret != TD_SUCCESS)
            {
                MLOGE("SS_RECMNG_DestroyTask[%d] failed[0x%08X]\n", taskIdx, ret);
            }
        }
    }

    RECMNG_DeinitMediaOps();

    RECMNG_DeinitMuxerCore();

    g_isRecmngInitialized = TD_FALSE;

    return TD_SUCCESS;
}

td_s32 SS_RECMNG_RegisterEvent(td_void)
{
    td_s32 ret;

    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_FILE_BEGIN);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_FILE_END);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_MANUAL_SPLIT_FILE_END);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_ERROR);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_MUXER_CNT_CHANGE);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_TASK_START);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_TASK_STOP);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    ret = SS_EVTHUB_Register(OT_EVENT_RECMNG_TASK_AUTO_STOP);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}
