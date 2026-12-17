/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "stg_dev.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/prctl.h>
#include "securec.h"

#include "ot_mw_type.h"
#include "ss_log.h"
#include "stg_common.h"
#include "stg_devinfo.h"
#include "stg_devfsm.h"
#include "stg_devmonitor.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */
typedef struct {
    TD_MW_PTR devInfo;
    TD_MW_PTR devFsm;
    TD_MW_PTR devMonitor;
} StgDevCtx;

static TD_S32 STG_DEV_FSMEventCB(const TD_VOID *stateMachine, const TD_VOID *priv, TD_S32 event, TD_S32 retVal)
{
    MW_UNUSED(stateMachine);
    MW_UNUSED(retVal);
    OT_LOG_INFO(MODULE_STORAGE, "event(%d) handled!\n", event);
    StgDevCtx *devCtx = (StgDevCtx *)priv;
    if ((devCtx != NULL) && (devCtx->devMonitor != NULL)) {
        STG_DEVMONITOR_ResumeNotify(devCtx->devMonitor);
    }
    return TD_SUCCESS;
}

TD_S32 STG_DEV_Create(const StgDevCfg *devCfg, TD_MW_PTR *dev)
{
    if ((dev == NULL) || (devCfg == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    StgDevFsmCfg devFsmCfg = { 0 };
    StgDevCtx *devCtx = (StgDevCtx *)malloc(sizeof(StgDevCtx));
    if (devCtx == NULL) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = memset_s(devCtx, sizeof(StgDevCtx), 0x00, sizeof(StgDevCtx));
    if (ret != EOK) {
        free(devCtx);
        devCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_DEVINFO_Create(devCfg->devPortNo, devCfg->devErrCountThr, devCfg->partitionPath, &devCtx->devInfo);
    if (ret != TD_SUCCESS) {
        free(devCtx);
        devCtx = NULL;
        return ret;
    }

    devFsmCfg.fsTool = devCfg->fsTool;
    devFsmCfg.storage = devCfg->storage;
    devFsmCfg.dev = devCtx;
    devFsmCfg.onStateChange = devCfg->onStateChange;
    devFsmCfg.eventCallback = STG_DEV_FSMEventCB;
    ret = STG_DEVFSM_Create(&devFsmCfg, &devCtx->devFsm);
    if (ret != TD_SUCCESS) {
        STG_DEVINFO_Destroy(devCtx->devInfo);
        devCtx->devInfo = NULL;
        free(devCtx);
        devCtx = NULL;
        return ret;
    }

    ret = STG_DEVMONITOR_Create(devCtx->devInfo, devCtx->devFsm, &devCtx->devMonitor);
    if (ret != TD_SUCCESS) {
        STG_DEVFSM_Destroy(devCtx->devFsm);
        devCtx->devFsm = NULL;

        STG_DEVINFO_Destroy(devCtx->devInfo);
        devCtx->devInfo = NULL;

        free(devCtx);
        devCtx = NULL;
        return ret;
    }
    *dev = devCtx;
    return TD_SUCCESS;
}

TD_VOID STG_DEV_Destroy(TD_MW_PTR dev)
{
    StgDevCtx *devCtx = (StgDevCtx *)dev;
    if (devCtx == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "devctx is null\n");
        return;
    }

    if (devCtx->devMonitor != NULL) {
        STG_DEVMONITOR_Destroy(devCtx->devMonitor);
        devCtx->devMonitor = NULL;
    }

    if (devCtx->devFsm != NULL) {
        STG_DEVFSM_Destroy(devCtx->devFsm);
        devCtx->devFsm = NULL;
    }

    if (devCtx->devInfo != NULL) {
        STG_DEVINFO_Destroy(devCtx->devInfo);
        devCtx->devInfo = NULL;
    }

    free(devCtx);
    devCtx = NULL;
    return;
}

TD_S32 STG_DEV_GetState(TD_MW_PTR dev, StgDevState *devState)
{
    StgDevCtx *devCtx = (StgDevCtx *)dev;
    if ((devCtx == NULL) || (devCtx->devFsm == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    TD_S32 ret = STG_DEVFSM_GetCurState(devCtx->devFsm, devState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get dev state failure, and ret is:%x!\n", ret);
        return ret;
    }

    return TD_SUCCESS;
}

TD_S32 STG_DEV_GetInfo(TD_MW_PTR dev, OT_STORAGE_DEV_INFO_S *devInfo)
{
    StgDevCtx *devCtx = (StgDevCtx *)dev;
    if ((devCtx == NULL) || (devCtx->devInfo == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    return STG_DEVINFO_GetInfo(devCtx->devInfo, devInfo);
}

TD_S32 STG_DEV_PauseMonitor(TD_MW_PTR dev)
{
    StgDevCtx *devCtx = (StgDevCtx *)dev;
    if ((devCtx == NULL) || (devCtx->devMonitor == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    return STG_DEVMONITOR_StopNotify(devCtx->devMonitor);
}

TD_S32 STG_DEV_ResumeMonitor(TD_MW_PTR dev)
{
    StgDevCtx *devCtx = (StgDevCtx *)dev;
    if ((devCtx == NULL) || (devCtx->devMonitor == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    return STG_DEVMONITOR_RestartNotify(devCtx->devMonitor);
}

TD_BOOL STG_DEV_IsPaused(const TD_MW_PTR dev)
{
    const StgDevCtx *devCtx = (const StgDevCtx *)dev;
    if ((devCtx == NULL) || (devCtx->devMonitor == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    return STG_DEVMONITOR_IsStopNotify(devCtx->devMonitor);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
