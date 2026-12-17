/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "stg_proc.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include "securec.h"
#include "ss_log.h"
#ifdef ENABLE_PROC
#include "ss_userproc.h"
#endif
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

#define STG_SEC_TO_MSEC     1000

#define STG_MSEC_TO_USEC     1000

#ifdef ENABLE_PROC

static StgProcCtx g_stgProcHeader;

static TD_S32 STG_PROC_Show(OT_UPROC_SHOW_BUFFER_S *showBuf, TD_VOID *privData)
{
    MW_UNUSED(privData);
    if (!g_stgProcHeader.isValid) {
        return TD_SUCCESS;
    }
    (TD_VOID)SS_UPROC_Printf(showBuf, "Storage\n");
    TD_U32 i;
    for (i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (g_stgProcHeader.instes[i].isValid) {
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tpartition : %s\n", g_stgProcHeader.instes[i].partition);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tisRunning                 :%d\n", g_stgProcHeader.instes[i].isRunning);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tcurState               :%d\n", g_stgProcHeader.instes[i].curState);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tfsCheckTime(us): %llu\n", g_stgProcHeader.instes[i].fsCheckDuration);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tmountTime(us)     :%llu\n", g_stgProcHeader.instes[i].mountDuration);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tformatTime(us)    :%llu\n", g_stgProcHeader.instes[i].formatDuration);
            (TD_VOID)SS_UPROC_Printf(showBuf, "\tbFragmentSeverely:%d\n", g_stgProcHeader.instes[i].isFragmentSeverely);
        }
    }
    return TD_SUCCESS;
}

static OT_UPROC_ENTRY_S g_stgProcEntry;

static TD_VOID STG_PROC_Enable(TD_VOID)
{
    g_stgProcEntry.dirName = OT_UPROC_MW_DIR_NAME;
    g_stgProcEntry.entryName = STG_PROC_DIR_NAME;
    g_stgProcEntry.showProcFun = STG_PROC_Show;
    g_stgProcEntry.cmdProcFun = NULL;
    g_stgProcEntry.privData = NULL;

    if (g_stgProcHeader.isValid) {
        return;
    }
    if ((SS_UPROC_Init() == TD_SUCCESS) &&
        (SS_UPROC_AddDir(OT_UPROC_MW_DIR_NAME) == TD_SUCCESS) &&
        (SS_UPROC_AddEntry(OT_APPID_DCF, &g_stgProcEntry) == TD_SUCCESS)) {
        g_stgProcHeader.isValid = TD_TRUE;
    }

    return;
}

static TD_VOID STG_PROC_Disable(TD_VOID)
{
    if (!g_stgProcHeader.isValid) {
        return;
    }

    (TD_VOID)SS_UPROC_RemoveEntry(0, &g_stgProcEntry);
    (TD_VOID)SS_UPROC_RemoveDir(OT_UPROC_MW_DIR_NAME);
    (TD_VOID)SS_UPROC_DeInit();
    TD_S32 ret = memset_s(&g_stgProcHeader, sizeof(StgProcCtx), 0x00, sizeof(StgProcCtx));
    if (ret != EOK) {
        OT_LOG_ERR("STG_PROC", "memset_s g_stgProcHeader failed, ret=0x%x\n", ret);
    }
    return;
}

static StgProcInstInfo *STG_PROC_GetFreeInst(TD_VOID)
{
    for (TD_U8 i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (!g_stgProcHeader.instes[i].isValid) {
            g_stgProcHeader.instes[i].isValid = TD_TRUE;
            return &g_stgProcHeader.instes[i];
        }
    }

    return NULL;
}

static StgProcInstInfo *STG_PROC_GetBusyInst(const TD_MW_PTR inst)
{
    for (TD_U8 i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (g_stgProcHeader.instes[i].isValid) {
            if (g_stgProcHeader.instes[i].stgInst == inst) {
                return &g_stgProcHeader.instes[i];
            }
        }
    }

    return NULL;
}

static TD_BOOL STG_PROC_IsAllInstDisabled(TD_VOID)
{
    for (TD_U8 i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (g_stgProcHeader.instes[i].isValid) {
            return TD_FALSE;
        }
    }

    return TD_TRUE;
}

static TD_U64 STG_PROC_GetExecTimeCost(const struct timeval *startTime, const struct timeval *endTime)
{
    if (((TD_U64)(endTime->tv_sec - startTime->tv_sec)) < (ULLONG_MAX / (STG_SEC_TO_MSEC * STG_MSEC_TO_USEC))) {
        TD_U64 timeCost = (TD_U64)(endTime->tv_sec - startTime->tv_sec) * STG_SEC_TO_MSEC * STG_MSEC_TO_USEC +
        (endTime->tv_usec - startTime->tv_usec);
        return timeCost;
    } else {
        OT_LOG_ERR("STG_PROC", "Exceeded the upper limit of u64. \n");
        return TD_FALSE;
    }
}
#endif

TD_VOID STG_PROC_EnableInst(TD_MW_PTR inst, const TD_CHAR *partition)
{
#ifdef ENABLE_PROC
    STG_PROC_Enable();
    StgProcInstInfo *stgInst = STG_PROC_GetFreeInst();
    if (stgInst == NULL) {
        return;
    }
    stgInst->stgInst = inst;
    TD_S32 ret = snprintf_s(stgInst->partition, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s", partition);
    if (ret < 0) {
        OT_LOG_ERR("STG_PROC", "snprintf_s stgInst->partition failed\n");
        return;
    }
    stgInst->isRunning = TD_TRUE;
#else
    MW_UNUSED(inst);
    MW_UNUSED(partition);
#endif

    return;
}

TD_VOID STG_PROC_DisableInst(TD_MW_PTR inst)
{
#ifdef ENABLE_PROC
    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }

    TD_S32 ret = memset_s(stgInst, sizeof(StgProcInstInfo), 0x00, sizeof(StgProcInstInfo));
    if (ret != EOK) {
        OT_LOG_ERR("STG_PROC", "memset_s stgInst failed, ret=0x%x\n", ret);
    }

    if (STG_PROC_IsAllInstDisabled()) {
        STG_PROC_Disable();
    }
#else
    MW_UNUSED(inst);
#endif

    return;
}

TD_VOID STG_PROC_RefRunningState(TD_MW_PTR inst, TD_BOOL isRunning)
{
#ifdef ENABLE_PROC
    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }
    stgInst->isRunning = isRunning;
#else
    MW_UNUSED(inst);
    MW_UNUSED(isRunning);
#endif

    return;
}

TD_VOID STG_PROC_RefCurState(TD_MW_PTR inst, OT_STORAGE_STATE_E state)
{
#ifdef ENABLE_PROC
    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }
    stgInst->curState = state;
#else
    MW_UNUSED(inst);
    MW_UNUSED(state);
#endif

    return;
}

TD_VOID STG_PROC_SetStartTime(TD_MW_PTR inst, StgProcDurationType state)
{
#ifdef ENABLE_PROC
    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }

    if (state == STG_PROC_DURATION_TYPE_FSCHECK) {
        (TD_VOID)gettimeofday(&stgInst->fsCheckStartTime, NULL);
    } else if (state == STG_PROC_DURATION_TYPE_FORMAT) {
        (TD_VOID)gettimeofday(&stgInst->fmtStartTime, NULL);
    } else {
        (TD_VOID)gettimeofday(&stgInst->mountStartTime, NULL);
    }
#else
    MW_UNUSED(inst);
    MW_UNUSED(state);
#endif

    return;
}

TD_VOID STG_PROC_RefDuration(TD_MW_PTR inst, StgProcDurationType state)
{
#ifdef ENABLE_PROC
    struct timeval endTime = { 0 };
    (TD_VOID)gettimeofday(&endTime, NULL);

    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }

    if (state == STG_PROC_DURATION_TYPE_FSCHECK) {
        stgInst->fsCheckDuration = STG_PROC_GetExecTimeCost(&stgInst->fsCheckStartTime, &endTime);
    } else if (state == STG_PROC_DURATION_TYPE_FORMAT) {
        stgInst->formatDuration = STG_PROC_GetExecTimeCost(&stgInst->fmtStartTime, &endTime);
    } else {
        stgInst->mountDuration = STG_PROC_GetExecTimeCost(&stgInst->mountStartTime, &endTime);
    }
#else
    MW_UNUSED(inst);
    MW_UNUSED(state);
#endif

    return;
}

TD_VOID STG_PROC_RefFragment(TD_MW_PTR inst, OT_STORAGE_FSTOOL_ERR_E err)
{
#ifdef ENABLE_PROC
    StgProcInstInfo *stgInst = STG_PROC_GetBusyInst(inst);
    if (stgInst == NULL) {
        return;
    }

    if (err == OT_STORAGE_FSTOOL_ERR_FRAGMENT_SEVERELY) {
        stgInst->isFragmentSeverely = TD_TRUE;
    } else {
        stgInst->isFragmentSeverely = TD_FALSE;
    }
#else
    MW_UNUSED(inst);
    MW_UNUSED(err);
#endif

    return;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
