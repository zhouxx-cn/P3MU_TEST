 /*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "stg_devfsm.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/prctl.h>
#include "securec.h"

#include "ot_mw_type.h"
#include "stg_fsm.h"
#include "ss_log.h"
#include "stg_common.h"
#include "stg_proc.h"
#include "stg_fstool.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

#define STG_DEVFSM_MSG_QUEUE_SIZE_MAX   2
#define STG_DEVFSM_MSG_PAYLOAD_LEN_MAX  64
#define STG_DEVFSM_STATE_STR_IDEL      "idel"
#define STG_DEVFSM_NAME                "stg_fsm"

typedef struct {
    TD_MW_PTR hFSM;
    TD_MW_PTR fsTool;
    TD_MW_PTR storage;
    StgDevState curState;
    OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange;
    STG_DEVFSM_EVENT_CALLBACK eventCallback;
} StgDevFsmCtx;

static TD_VOID STG_DEVFSM_PreHandle(const StgDevFsmCtx *devFsmCtx)
{
    StgFsState state = STG_FS_STATE_IDEL;
    STG_FSTOOL_GetState(devFsmCtx->fsTool, &state);
    if (state == STG_FS_STATE_MOUNTED) {
        if (STG_FSTOOL_Umount(devFsmCtx->fsTool, TD_TRUE) != TD_SUCCESS) {
            OT_LOG_ERR(MODULE_STORAGE, "umount failed!\n");
        }
    }
    return;
}

static TD_VOID STG_DEVFSM_HandleUnplugged(StgDevFsmCtx *devFsmCtx, const TD_CHAR *path, TD_U32 len)
{
    MW_UNUSED(len);
    STG_DEVFSM_PreHandle(devFsmCtx);
    STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_IDEL);
    STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_DEV_UNPLUGGED);
    devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_DEV_UNPLUGGED, 0);
    return;
}

static TD_VOID STG_DEVFSM_HandleConnecting(StgDevFsmCtx *devFsmCtx, const TD_CHAR *path, TD_U32 len)
{
    MW_UNUSED(len);
    STG_DEVFSM_PreHandle(devFsmCtx);
    STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_IDEL);
    STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_DEV_CONNECTING);
    devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_DEV_CONNECTING, 0);
    return;
}

static TD_VOID STG_DEVFSM_HandleConnected(StgDevFsmCtx *devFsmCtx, const TD_CHAR *path, TD_U32 len)
{
    MW_UNUSED(len);
    STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_CHECKING);
    devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_FS_CHECKING, TD_SUCCESS);
    STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_FS_CHECKING);
    STG_PROC_SetStartTime(devFsmCtx->storage, STG_PROC_DURATION_TYPE_FSCHECK);
    OT_STORAGE_FSTOOL_ERR_E fsToolErr = STG_FSTOOL_Check(devFsmCtx->fsTool, devFsmCtx->storage);
    STG_PROC_RefDuration(devFsmCtx->storage, STG_PROC_DURATION_TYPE_FSCHECK);
    if ((fsToolErr == OT_STORAGE_FSTOOL_SUCCESS) || (fsToolErr == OT_STORAGE_FSTOOL_ERR_FRAGMENT_SEVERELY)) {
        // do nothing
    } else if ((fsToolErr == OT_STORAGE_FSTOOL_ERR_FS_EXCEPTION) ||
        (fsToolErr == OT_STORAGE_FSTOOL_ERR_FS_NOT_64K_CLUSTER)) {
        STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_FS_EXCEPTION);
        STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_EXCEPTION);
        devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_FS_EXCEPTION, fsToolErr);
        return;
    } else {
        STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_FS_CHECK_FAILED);
        STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_CHECK_FAILED);
        devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_FS_CHECK_FAILED, fsToolErr);
        return;
    }

    STG_PROC_RefFragment(devFsmCtx->storage, fsToolErr);

    (TD_VOID)STG_FSTOOL_Umount(devFsmCtx->fsTool, TD_FALSE);  // fault tolerant for mounted not via storage

    TD_S32 ret = STG_FSTOOL_Mount(devFsmCtx->fsTool, devFsmCtx->storage);
    if (ret != TD_SUCCESS) {
        STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_MOUNT_FAILED);
        STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_MOUNT_FAILED);
        devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_MOUNT_FAILED, ret);
    } else {
        STG_PROC_RefCurState(devFsmCtx->storage, OT_STORAGE_STATE_MOUNTED);
        STG_FSTOOL_SetState(devFsmCtx->fsTool, STG_FS_STATE_MOUNTED);
        devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_MOUNTED, fsToolErr);
    }
    return;
}

static TD_VOID STG_DEVFSM_HandleError(const StgDevFsmCtx *devFsmCtx, const TD_CHAR *path, TD_U32 len,
    TD_U32 arg)
{
    MW_UNUSED(len);
    devFsmCtx->onStateChange(devFsmCtx->storage, path, OT_STORAGE_STATE_DEV_ERROR, (TD_S32)arg);
    return;
}

static TD_VOID STG_DEVFSM_HandleFailed(const StgDevFsmCtx *devFsmCtx, const TD_CHAR *pszPartitionPath,
    TD_U32 len)
{
    OT_LOG_ERR(MODULE_STORAGE, "sd card connect failed!\n");
    devFsmCtx->onStateChange(devFsmCtx->storage, pszPartitionPath, OT_STORAGE_STATE_DEV_CONNECT_FAILED, (TD_S32)len);
    return;
}

static TD_S32 STG_DEVFSM_HandleEvent(TD_VOID *priv, const MsgInfo *msg)
{
    TD_CHAR partitionPath[OT_STORAGE_PATH_LEN_MAX] = { 0 };
    StgDevFsmCtx *devFsmCtx = (StgDevFsmCtx *)priv;
    TD_S32 ret = STG_FSTOOL_GetPartitionPath(devFsmCtx->fsTool, partitionPath, OT_STORAGE_PATH_LEN_MAX);
    if (ret != TD_SUCCESS) {
        return ret;
    }

    switch (msg->what) {
        case STG_DEV_STATE_UNPLUGGED:
            STG_DEVFSM_HandleUnplugged(devFsmCtx, partitionPath, OT_STORAGE_PATH_LEN_MAX);
            break;
        case STG_DEV_STATE_CONNECTING:
            STG_DEVFSM_HandleConnecting(devFsmCtx, partitionPath, OT_STORAGE_PATH_LEN_MAX);
            break;
        case STG_DEV_STATE_CONNECTED:
            // connect state need check arg1,arg1 represent erron cnt changed.
            if (msg->arg1 == 0) {
                STG_DEVFSM_HandleConnected(devFsmCtx, partitionPath, OT_STORAGE_PATH_LEN_MAX);
            } else {
                STG_DEVFSM_HandleError(devFsmCtx, partitionPath, OT_STORAGE_PATH_LEN_MAX, msg->arg1);
            }
            break;
        case STG_DEV_STATE_CONNECT_FAIL:
            STG_DEVFSM_HandleFailed(devFsmCtx, partitionPath, OT_STORAGE_PATH_LEN_MAX);
            break;
        case STG_DEV_STATE_IDEL:
            break;
        default:
            break;
    }
    return TD_SUCCESS;
}

static TD_S32 STG_DEVFSM_StateEnter(const TD_VOID *priv, const TD_CHAR *stateName)
{
    OT_LOG_INFO(MODULE_STORAGE, "enter state(%s)!\n", stateName);
    MW_UNUSED(priv);
    return TD_SUCCESS;
}

static TD_S32 STG_DEVFSM_StateExit(const TD_VOID *priv, const TD_CHAR *stateName)
{
    OT_LOG_INFO(MODULE_STORAGE, "exit state(%s)!\n", stateName);
    MW_UNUSED(priv);
    return TD_SUCCESS;
}

static TD_S32 STG_DEVFSM_Configure(TD_MW_PTR hFSM, const StgDevFsmCfg *fsmCfg, StgDevFsmCtx *devFsm)
{
    OtFsmState idleState;
    TD_S32 ret = snprintf_s(idleState.stateName, MAX_STATE_NAME_LEN, strlen(STG_DEVFSM_STATE_STR_IDEL), "%s",
        STG_DEVFSM_STATE_STR_IDEL);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s failure ret %d!\n", ret);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    idleState.handlerCallback = STG_DEVFSM_HandleEvent;
    idleState.enterCallback = STG_DEVFSM_StateEnter;
    idleState.exitCallback = STG_DEVFSM_StateExit;
    idleState.priv = (TD_VOID*)devFsm;
    ret = STG_FSM_AddState(hFSM, &idleState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fsm add state failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_FSM_SetInitState(hFSM, &idleState);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fsm set init state failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_FSM_RegMsgCallback(devFsm->hFSM, fsmCfg->eventCallback, (TD_VOID *)fsmCfg->dev);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fsm reg event cb failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    return TD_SUCCESS;
}

TD_S32 STG_DEVFSM_Create(const StgDevFsmCfg *fsmCfg, TD_MW_PTR *devFsm)
{
    if ((devFsm == NULL) || (fsmCfg == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    StgDevFsmCtx *devFsmCtx = (StgDevFsmCtx *)malloc(sizeof(StgDevFsmCtx));
    if (devFsmCtx == NULL) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    if (memset_s(devFsmCtx, sizeof(StgDevFsmCtx), 0x00, sizeof(StgDevFsmCtx)) != EOK) {
        free(devFsmCtx);
        devFsmCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    devFsmCtx->fsTool = fsmCfg->fsTool;
    devFsmCtx->storage = fsmCfg->storage;
    devFsmCtx->curState = STG_DEV_STATE_IDEL;
    devFsmCtx->onStateChange = fsmCfg->onStateChange;

    TD_CHAR fsmName[OT_STORAGE_PATH_LEN_MAX] = { 0 };
    TD_S32 ret = snprintf_s(fsmName, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s_%p", STG_DEVFSM_NAME,
        fsmCfg->storage);
    if (ret < 0) {
        free(devFsmCtx);
        devFsmCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_FSM_Create(&devFsmCtx->hFSM, STG_DEVFSM_MSG_QUEUE_SIZE_MAX, STG_DEVFSM_MSG_PAYLOAD_LEN_MAX, fsmName);
    if (ret != TD_SUCCESS) {
        free(devFsmCtx);
        devFsmCtx = NULL;
        OT_LOG_ERR(MODULE_STORAGE, "create fsm failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_DEVFSM_Configure(devFsmCtx->hFSM, fsmCfg, devFsmCtx);
    if (ret != TD_SUCCESS) {
        (TD_VOID)STG_FSM_Destroy(devFsmCtx->hFSM);
        free(devFsmCtx);
        devFsmCtx = NULL;
        return ret;
    }

    ret = STG_FSM_Start(devFsmCtx->hFSM);
    if (ret != TD_SUCCESS) {
        (TD_VOID)STG_FSM_Destroy(devFsmCtx->hFSM);
        free(devFsmCtx);
        devFsmCtx = NULL;
        OT_LOG_ERR(MODULE_STORAGE, "start fsm failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    *devFsm = devFsmCtx;
    return TD_SUCCESS;
}

TD_VOID STG_DEVFSM_Destroy(TD_MW_PTR devFsm)
{
    StgDevFsmCtx *devFsmCtx = (StgDevFsmCtx *)devFsm;
    if ((devFsmCtx == NULL) || (devFsmCtx->hFSM == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "devfsm is NULL!\n");
        return;
    }
    (TD_VOID)STG_FSM_Destroy(devFsmCtx->hFSM);
    free(devFsmCtx);
    devFsmCtx = NULL;
    return;
}

TD_S32 STG_DEVFSM_SendEvent(TD_MW_PTR devFsm, const StgDevEventInfo *eventInfo)
{
    MsgInfo msg = { 0 };
    StgDevFsmCtx *devFsmCtx = (StgDevFsmCtx *)devFsm;
    if ((devFsmCtx == NULL) || (eventInfo == NULL) || (devFsmCtx->hFSM == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    devFsmCtx->curState = eventInfo->devState;
    msg.what = eventInfo->devState;
    msg.arg1 = eventInfo->errorCnt;
    TD_S32 ret = STG_FSM_SendAsync(devFsmCtx->hFSM, &msg, 0);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "fsm send event failure!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    return TD_SUCCESS;
}

TD_S32 STG_DEVFSM_GetCurState(const TD_MW_PTR devFsm, StgDevState *devState)
{
    const StgDevFsmCtx *devFsmCtx = (const StgDevFsmCtx *)devFsm;
    if ((devFsmCtx == NULL) || (devState == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    *devState = devFsmCtx->curState;
    return TD_SUCCESS;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
