/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef OT_FINITE_STATEMACHINE_H
#define OT_FINITE_STATEMACHINE_H

#include "ot_mw_type.h"
#include "Message.h"

#define MAX_STATE_NAME_LEN 64

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

typedef TD_S32 (*STG_FSM_StateHandleEvent)(TD_VOID *priv, const MsgInfo *msg);

typedef TD_S32 (*STG_FSM_StateEnter)(const TD_VOID *priv, const TD_CHAR *stateName);

typedef TD_S32 (*STG_FSM_StateExit)(const TD_VOID *priv, const TD_CHAR *stateName);

typedef TD_S32 (*STG_FSM_EventCallback)(const TD_VOID *stateMachine, const TD_VOID *priv, TD_S32 event, TD_S32 retVal);

typedef struct {
    TD_CHAR stateName[MAX_STATE_NAME_LEN];
    STG_FSM_StateHandleEvent handlerCallback;
    STG_FSM_StateEnter enterCallback;
    STG_FSM_StateExit exitCallback;
    TD_VOID *priv;
} OtFsmState;

typedef struct {
    TD_S32 msgType;
    OtFsmState *srcState;
    OtFsmState *destState;
} OtFsmStateTrans;

TD_S32 STG_FSM_Create(TD_MW_PTR *stateMachine, const TD_U32 maxQueueSize,
    const TD_U32 msgPayloadLen, const TD_CHAR *fsmName);

TD_S32 STG_FSM_Destroy(TD_MW_PTR stateMachine);

TD_S32 STG_FSM_AddState(TD_MW_PTR stateMachine, const OtFsmState *state);

TD_S32 STG_FSM_RegMsgCallback(TD_MW_PTR stateMachine, STG_FSM_EventCallback eventCallback, TD_VOID *priv);

TD_S32 STG_FSM_SetInitState(TD_MW_PTR stateMachine, const OtFsmState *state);

TD_S32 STG_FSM_Start(TD_MW_PTR stateMachine);

TD_S32 STG_FSM_SendAsync(TD_MW_PTR stateMachine, const MsgInfo *msg, const TD_U64 delayUs);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif  // __OT_FINITE_STATEMACHINE_H__
