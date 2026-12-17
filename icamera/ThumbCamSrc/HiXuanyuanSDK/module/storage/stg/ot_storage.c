/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2026. All rights reserved.
 */
#include "ss_storage.h"
#include <pthread.h>
#include "securec.h"

#include "ss_log.h"
#include "stg_common.h"
#include "stg_proc.h"
#include "stg_fstool.h"
#include "stg_dev.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

typedef struct {
    pthread_mutex_t lock;
    TD_BOOL isUsed;
    TD_MW_PTR fsTool;
    TD_MW_PTR dev;
} StgInst;

static pthread_mutex_t g_moduleLock = PTHREAD_MUTEX_INITIALIZER;
static StgInst g_insts[OT_STORAGE_INST_CNT_MAX] = {
    { PTHREAD_MUTEX_INITIALIZER, TD_FALSE, TD_NULL, TD_NULL },
    { PTHREAD_MUTEX_INITIALIZER, TD_FALSE, TD_NULL, TD_NULL }
};

static TD_S32 StgCheckInstInvalid(const StgInst *storage)
{
    TD_U8 i;
    if (storage == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, " storage null ptr err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    for (i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (g_insts[i].isUsed && (&g_insts[i] == storage)) {
            break;
        }
    }
    if (i == OT_STORAGE_INST_CNT_MAX) {
        OT_LOG_ERR(MODULE_STORAGE, "invalid instance\n");
        return OT_ERR_STORAGE_INVALID_HANDLE;
    }
    return TD_SUCCESS;
}

static StgInst *StgAllocInst(void)
{
    TD_U8 i;
    for (i = 0; i < OT_STORAGE_INST_CNT_MAX; i++) {
        if (!g_insts[i].isUsed) {
            g_insts[i].isUsed = TD_TRUE;
            return &g_insts[i];
        }
    }
    return NULL;
}

static TD_VOID StgFreeInst(StgInst *inst)
{
    inst->isUsed = TD_FALSE;
    inst->fsTool = NULL;
    inst->dev = NULL;
    return;
}

TD_S32 SS_STORAGE_RegisterFSTool(const OT_STORAGE_FS_TOOL_S *fsTool)
{
    if ((fsTool == NULL) || (fsTool->pfnCheck == NULL) || (fsTool->pfnFormat == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, " null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    if (strlen(fsTool->aszFSType) == 0) {
        OT_LOG_ERR(MODULE_STORAGE, "len of aszFSType is invalid!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    TD_S32 ret = STG_FSTOOL_Register(fsTool);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "STG_FSTOOL_Register failed %#x\n", ret);
    }
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

TD_S32 SS_STORAGE_UnregisterFSTool(const TD_CHAR *fsType)
{
    if (fsType == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    TD_S32 ret = STG_FSTOOL_Unregister(fsType);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "FSType(%s) is not support\n", fsType);
    }
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

static TD_S32 StgCheckStgCfgInvalid(const OT_STORAGE_CFG_S *cfg)
{
    TD_CHAR mntPath[PATH_MAX + 1] = { 0 };
    if (cfg->u8DevErrCountThr == 0) {
        OT_LOG_ERR(MODULE_STORAGE, "param DevErrCountThr should be over 0!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    if (strlen(cfg->aszPartitionPath) == 0) {
        OT_LOG_ERR(MODULE_STORAGE, "param cfg->aszPartitionPath length is 0\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    if (realpath(cfg->aszMountPath, mntPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "mountPath is illegal(system errno %d)\n", errno);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    return TD_SUCCESS;
}

static TD_S32 StgInitFstool(const OT_STORAGE_CFG_S *stgCfg, StgInst *inst)
{
    StgFstoolCfg fsToolCfg = { 0 };
    TD_S32 ret = snprintf_s(fsToolCfg.partitionPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        stgCfg->aszPartitionPath);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s FSToolCfg partitionPath failed!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    ret = snprintf_s(fsToolCfg.mountPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        stgCfg->aszMountPath);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s FSToolCfg MountPath failed!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_FSTOOL_Create(&fsToolCfg, &inst->fsTool);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "FSTool create failure!\n");
    }
    return ret;
}

static TD_VOID StgDeinitFstool(StgInst *inst)
{
    STG_FSTOOL_Destroy(inst->fsTool);
    inst->fsTool = NULL;
}

static TD_S32 StgInitDev(const OT_STORAGE_CFG_S *stgCfg, const OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange,
    StgInst *inst)
{
    StgDevCfg devCfg = { 0 };
    devCfg.devPortNo = stgCfg->u8DevPortNo;
    devCfg.devErrCountThr = stgCfg->u8DevErrCountThr;
    TD_S32 ret = snprintf_s(devCfg.partitionPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        stgCfg->aszPartitionPath);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s dev partitionPath failed!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    devCfg.storage = (TD_MW_PTR)inst;
    devCfg.fsTool = inst->fsTool;
    devCfg.onStateChange = onStateChange;
    ret = STG_DEV_Create(&devCfg, &inst->dev);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "dev create failure!\n");
    }
    return ret;
}

static TD_VOID StgDeinitDev(StgInst *inst)
{
    STG_DEV_Destroy(inst->dev);
    inst->dev = NULL;
}

TD_S32 SS_STORAGE_Create(const OT_STORAGE_CFG_S *stgCfg, const OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange,
    TD_MW_PTR *storage)
{
    if ((storage == NULL) || (stgCfg == NULL) || (onStateChange == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    TD_S32 ret = StgCheckStgCfgInvalid(stgCfg);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckStgCfgInvalid failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    StgInst *inst = StgAllocInst();
    if (inst == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "has no free inst!\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_INST_CNT_UPPER_LIMIT;
    }
    ret = StgInitFstool(stgCfg, inst);
    if (ret != TD_SUCCESS) {
        StgFreeInst(inst);
        OT_LOG_ERR(MODULE_STORAGE, "StgInitFstool init failed!\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    ret = StgInitDev(stgCfg, onStateChange, inst);
    if (ret != TD_SUCCESS) {
        StgDeinitFstool(inst);
        StgFreeInst(inst);
        OT_LOG_ERR(MODULE_STORAGE, "StgInitDev failed!\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }

    *storage = inst;
    STG_PROC_EnableInst((TD_MW_PTR)inst, stgCfg->aszPartitionPath);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return TD_SUCCESS;
}

TD_S32 SS_STORAGE_Destroy(TD_MW_PTR storage)
{
    if (storage == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, " storage null ptr err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);

    TD_S32 ret = StgCheckInstInvalid(storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    StgInst *inst = (StgInst *)storage;
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    StgDeinitDev(inst);
    StgFsState fsState = STG_FS_STATE_IDEL;
    STG_FSTOOL_GetState(inst->fsTool, &fsState);
    if (fsState == STG_FS_STATE_MOUNTED) {
        (TD_VOID)STG_FSTOOL_Umount(inst->fsTool, TD_TRUE);
    }
    StgDeinitFstool(inst);
    StgFreeInst(inst);
    STG_PROC_DisableInst((TD_MW_PTR)inst);
    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return TD_SUCCESS;
}

static OT_STORAGE_STATE_E StgGetStateAccordToFsState(const StgInst *inst)
{
    StgFsState fsState = STG_FS_STATE_IDEL;
    STG_FSTOOL_GetState(inst->fsTool, &fsState);
    OT_STORAGE_STATE_E stgState;
    switch (fsState) {
        case STG_FS_STATE_CHECKING:
            stgState = OT_STORAGE_STATE_FS_CHECKING;
            break;
        case STG_FS_STATE_CHECK_FAILED:
            stgState = OT_STORAGE_STATE_FS_CHECK_FAILED;
            break;
        case STG_FS_STATE_EXCEPTION:
            stgState = OT_STORAGE_STATE_FS_EXCEPTION;
            break;
        case STG_FS_STATE_MOUNTED:
            stgState = OT_STORAGE_STATE_MOUNTED;
            break;
        default:
            stgState = OT_STORAGE_STATE_MOUNT_FAILED;
            break;
    }
    return stgState;
}

TD_S32 SS_STORAGE_GetState(TD_MW_PTR storage, OT_STORAGE_STATE_E *state)
{
    if (state == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    StgInst *inst = (StgInst *)storage;
    TD_S32 ret = StgCheckInstInvalid(inst);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    if (STG_DEV_IsPaused(inst->dev)) {
        OT_LOG_ERR(MODULE_STORAGE, "storage is paused\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_PAUSED;
    }

    StgDevState devState = STG_DEV_STATE_IDEL;
    ret = STG_DEV_GetState(inst->dev, &devState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get dev state failure\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    if (devState == STG_DEV_STATE_IDEL) {
        *state = OT_STORAGE_STATE_IDLE;
    } else if (devState == STG_DEV_STATE_UNPLUGGED) {
        *state = OT_STORAGE_STATE_DEV_UNPLUGGED;
    } else if (devState == STG_DEV_STATE_CONNECTING) {
        *state = OT_STORAGE_STATE_DEV_CONNECTING;
    } else if (devState == STG_DEV_STATE_CONNECT_FAIL) {
        *state = OT_STORAGE_STATE_DEV_CONNECT_FAILED;
    } else {
        *state = StgGetStateAccordToFsState(inst);
    }
    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

TD_S32 SS_STORAGE_GetFSInfo(TD_MW_PTR storage, OT_STORAGE_FS_INFO_S *fsInfo)
{
    StgFsState fsState = STG_FS_STATE_IDEL;
    if ((fsInfo == NULL) || (storage == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "%s  %d  null pointer err\n", __FUNCTION__, __LINE__);
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    StgInst *inst = (StgInst *)storage;
    TD_S32 ret = StgCheckInstInvalid(storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    if (STG_DEV_IsPaused(inst->dev)) {
        OT_LOG_ERR(MODULE_STORAGE, "storage is paused\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_PAUSED;
    }

    STG_FSTOOL_GetState(inst->fsTool, &fsState);
    if (fsState != STG_FS_STATE_MOUNTED) {
        OT_LOG_ERR(MODULE_STORAGE, "fs not mounted\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_FS_NOT_MOUNTED;
    }

    ret = STG_FSTOOL_GetInfo(inst->fsTool, fsInfo);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get fs info failure\n");
    }

    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

TD_S32 SS_STORAGE_GetDevInfo(TD_MW_PTR storage, OT_STORAGE_DEV_INFO_S *devInfo)
{
    StgDevState devState = STG_DEV_STATE_IDEL;
    if (devInfo == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    StgInst *inst = (StgInst *)storage;
    TD_S32 ret = StgCheckInstInvalid(inst);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    if (STG_DEV_IsPaused(inst->dev)) {
        OT_LOG_ERR(MODULE_STORAGE, "storage is paused!\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_PAUSED;
    }

    ret = STG_DEV_GetState(inst->dev, &devState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get dev state failure!\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }

    if ((devState == STG_DEV_STATE_UNPLUGGED) || (devState == STG_DEV_STATE_CONNECTING)) {
        OT_LOG_ERR(MODULE_STORAGE, "dev disconnect!\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return OT_ERR_STORAGE_DEV_DISCONNECT;
    }
    ret = STG_DEV_GetInfo(inst->dev, devInfo);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get dev info failure!\n");
    }
    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

static TD_S32 StgPrepareFormat(const StgInst *inst, StgFsState *state)
{
    if (STG_DEV_IsPaused(inst->dev)) {
        OT_LOG_ERR(MODULE_STORAGE, "storage is paused!\n");
        return OT_ERR_STORAGE_PAUSED;
    }
    StgDevState devState = STG_DEV_STATE_IDEL;
    TD_S32 ret = STG_DEV_GetState(inst->dev, &devState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get dev state failure!\n");
        return ret;
    }

    if ((devState == STG_DEV_STATE_UNPLUGGED) || (devState == STG_DEV_STATE_CONNECTING)) {
        OT_LOG_ERR(MODULE_STORAGE, "dev diconnect!\n");
        return OT_ERR_STORAGE_DEV_DISCONNECT;
    }
    StgFsState fsState = STG_FS_STATE_IDEL;
    STG_FSTOOL_GetState(inst->fsTool, &fsState);
    *state = fsState;
    if ((fsState == STG_FS_STATE_CHECKING) || (fsState == STG_FS_STATE_IDEL)) {
        OT_LOG_ERR(MODULE_STORAGE, "fs is checking now or idle state!\n");
        return OT_ERR_STORAGE_FS_CHECKING;
    }
    if (fsState == STG_FS_STATE_MOUNTED) {
        ret = STG_FSTOOL_Umount(inst->fsTool, TD_TRUE);
        if (ret != TD_SUCCESS) {
            OT_LOG_ERR(MODULE_STORAGE, "fs umout failure!\n");
            return ret;
        }
    } else {
        (TD_VOID)STG_FSTOOL_Umount(inst->fsTool, TD_FALSE); // fault tolerant for fs has been mounted.
    }
    return TD_SUCCESS;
}

static TD_VOID StgFailFormatResume(StgInst *storage, StgFsState fsState)
{
    if (fsState != STG_FS_STATE_MOUNTED) {
        return;
    }
    (TD_VOID)STG_FSTOOL_Mount(storage->fsTool, storage);
}

TD_S32 SS_STORAGE_Format(TD_MW_PTR storage, const TD_CHAR *fsType, TD_U64 clusterSize)
{
    if (storage == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    TD_S32 ret = StgCheckInstInvalid(storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    StgInst *inst = (StgInst *)storage;
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    StgFsState fsState;
    ret = StgPrepareFormat(inst, &fsState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgPrepareFormat failure!\n");
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    STG_PROC_SetStartTime((TD_MW_PTR)inst, STG_PROC_DURATION_TYPE_FORMAT);
    ret = STG_FSTOOL_Format(inst->fsTool, fsType, clusterSize);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fs format failure!\n");
        StgFailFormatResume(inst, fsState);
        (TD_VOID)pthread_mutex_unlock(&inst->lock);
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    STG_PROC_RefDuration((TD_MW_PTR)inst, STG_PROC_DURATION_TYPE_FORMAT);

    ret = STG_FSTOOL_Mount(inst->fsTool, storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fs mount failure\n");
        STG_FSTOOL_SetState(inst->fsTool, STG_FS_STATE_MOUNT_FAILED);
    } else {
        STG_FSTOOL_SetState(inst->fsTool, STG_FS_STATE_MOUNTED);
    }
    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

TD_S32 SS_STORAGE_Pause(TD_MW_PTR storage)
{
    if (storage == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "%s  %d  null pointer err\n", __FUNCTION__, __LINE__);
        return OT_ERR_STORAGE_NULL_PTR;
    }
    (TD_VOID)pthread_mutex_lock(&g_moduleLock);
    TD_S32 ret = StgCheckInstInvalid(storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }

    StgInst *inst = (StgInst *)storage;
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    ret = STG_DEV_PauseMonitor(inst->dev);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "storage pause failure!\n");
    }

    STG_PROC_RefRunningState((TD_MW_PTR)inst, TD_FALSE);
    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

TD_S32 SS_STORAGE_Resume(TD_MW_PTR storage)
{
    if (storage == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, " storage null ptr err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }

    (TD_VOID)pthread_mutex_lock(&g_moduleLock);

    TD_S32 ret = StgCheckInstInvalid(storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "StgCheckInstInvalid invalid\n");
        (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
        return ret;
    }
    StgInst *inst = (StgInst *)storage;
    (TD_VOID)pthread_mutex_lock(&inst->lock);
    ret = STG_DEV_ResumeMonitor(inst->dev);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "storage resume failure\n");
        STG_PROC_RefRunningState((TD_MW_PTR)inst, TD_FALSE);
    } else {
        STG_PROC_RefRunningState((TD_MW_PTR)inst, TD_TRUE);
    }

    (TD_VOID)pthread_mutex_unlock(&inst->lock);
    (TD_VOID)pthread_mutex_unlock(&g_moduleLock);
    return ret;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
