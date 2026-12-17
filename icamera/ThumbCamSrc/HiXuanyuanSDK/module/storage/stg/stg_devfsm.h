/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STG_DEVFSM_H
#define STG_DEVFSM_H

#include "ss_storage.h"
#include "stg_dev.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

typedef TD_S32 (*STG_DEVFSM_EVENT_CALLBACK)(const TD_VOID *stateMachine, const TD_VOID *priv, TD_S32 event,
    TD_S32 retVal);

typedef struct {
    TD_MW_PTR fsTool;
    TD_MW_PTR dev;
    TD_MW_PTR storage;
    OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange;
    STG_DEVFSM_EVENT_CALLBACK eventCallback;
} StgDevFsmCfg;

TD_S32 STG_DEVFSM_Create(const StgDevFsmCfg *fsmCfg, TD_MW_PTR *devFsm);
TD_VOID STG_DEVFSM_Destroy(TD_MW_PTR devFsm);
TD_S32 STG_DEVFSM_SendEvent(TD_MW_PTR devFsm, const StgDevEventInfo *eventInfo);
TD_S32 STG_DEVFSM_GetCurState(const TD_MW_PTR devFsm, StgDevState *devState);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* __STG_DEVFSM_H__ */

