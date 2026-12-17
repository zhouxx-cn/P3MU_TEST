/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "stg_fsm.h"

#include <cstdlib>
#include <unistd.h>
#include <cstring>
#include <pthread.h>
#include "ot_mw_type.h"
#include "securec.h"
#include "fsm_common.h"
#include "FsmState.h"
#include "OtStateMachine.h"
#include "FsmOberver.h"

using Storage::OtStateMachine;
using Storage::FsmState;
using Storage::OtState;
using Storage::FsmOberver;
using Storage::MOD_NAME_FSM;

namespace {
struct FsmInstanceCtx {
    OtStateMachine *stateMachine;
    pthread_mutex_t instanceLock;
    std::list<FsmState *> fsmStateList;
    FsmOberver *fsmOberver;
};

struct FsmContext {
    pthread_mutex_t listLock = PTHREAD_MUTEX_INITIALIZER;
    std::list<FsmInstanceCtx *> fsmInstanceList;
};
}

static FsmContext g_fsmContext;

static TD_BOOL FsmCheckInstanceExist(const FsmInstanceCtx &fsmInstance)
{
    FSM_LOCK(g_fsmContext.listLock);
    std::list<FsmInstanceCtx *>::iterator msgIter = g_fsmContext.fsmInstanceList.begin();

    for (; msgIter != g_fsmContext.fsmInstanceList.end(); ++msgIter) {
        if (&fsmInstance == *msgIter) {
            FSM_UNLOCK(g_fsmContext.listLock);
            return TD_TRUE;
        }
    }
    FSM_UNLOCK(g_fsmContext.listLock);
    return TD_FALSE;
}

static TD_VOID FsmAddInstance(FsmInstanceCtx &fsmInstance)
{
    FSM_LOCK(g_fsmContext.listLock);

    g_fsmContext.fsmInstanceList.push_back(&fsmInstance);

    FSM_UNLOCK(g_fsmContext.listLock);
}

static TD_VOID FsmDelInstance(const FsmInstanceCtx &fsmInstance)
{
    FSM_LOCK(g_fsmContext.listLock);

    std::list<FsmInstanceCtx *>::iterator msgIter = g_fsmContext.fsmInstanceList.begin();

    for (; msgIter != g_fsmContext.fsmInstanceList.end(); ++msgIter) {
        if (&fsmInstance == *msgIter) {
            g_fsmContext.fsmInstanceList.erase(msgIter);
            break;
        }
    }
    FSM_UNLOCK(g_fsmContext.listLock);
}

static FsmState *FsmFindState(FsmInstanceCtx &fsmInstance, const OtFsmState &state)
{
    std::list<FsmState *>::iterator msgIter = fsmInstance.fsmStateList.begin();

    for (; msgIter != fsmInstance.fsmStateList.end(); ++msgIter) {
        FsmState *fsmState = *msgIter;
        std::string stateName(state.stateName);
        if (stateName == fsmState->Name()) {
            return fsmState;
        }
    }

    return nullptr;
}

TD_S32 STG_FSM_Create(TD_MW_PTR *stateMachine, const TD_U32 maxQueueSize,
    const TD_U32 msgPayloadLen, const TD_CHAR *fsmName)
{
    FSM_RETURN_IF_NULL(fsmName);
    FSM_RETURN_IF_NULL(stateMachine);
    auto fsmInstance = new (std::nothrow) FsmInstanceCtx();
    if (fsmInstance == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "malloc FsmInstanceCtx failed\n");
        return TD_FAILURE;
    }
    fsmInstance->stateMachine = new (std::nothrow) OtStateMachine();
    if (fsmInstance->stateMachine == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "create OtStateMachine  error !\n");
        delete fsmInstance;
        fsmInstance = nullptr;
        return TD_FAILURE;
    }
    if (fsmInstance->stateMachine->Init(maxQueueSize, msgPayloadLen, fsmName) != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "OtStateMachine init error !\n");
        delete fsmInstance->stateMachine;
        fsmInstance->stateMachine = nullptr;
        delete fsmInstance;
        fsmInstance = nullptr;
        return TD_FAILURE;
    }

    fsmInstance->fsmStateList.clear();

    fsmInstance->fsmOberver = nullptr;

    (TD_VOID)pthread_mutex_init(&fsmInstance->instanceLock, nullptr);

    FsmAddInstance(*fsmInstance);

    *stateMachine = static_cast<TD_VOID *>(fsmInstance);
    return TD_SUCCESS;
}

TD_S32 STG_FSM_Destroy(TD_MW_PTR stateMachine)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    if (fsmInstance->stateMachine != nullptr) {
        TD_S32 ret = fsmInstance->stateMachine->Stop();
        if (ret != TD_SUCCESS) {
            OT_LOG_ERR(MOD_NAME_FSM, "stateMachine stop failed\n");
        }
        delete fsmInstance->stateMachine;
        fsmInstance->stateMachine = nullptr;
    }

    if (fsmInstance->fsmOberver != nullptr) {
        delete fsmInstance->fsmOberver;
        fsmInstance->fsmOberver = nullptr;
    }

    std::list<FsmState *>::iterator msgIter = fsmInstance->fsmStateList.begin();
    while (msgIter != fsmInstance->fsmStateList.end()) {
        FsmState *fsmState = *msgIter;
        delete fsmState;
        fsmState = nullptr;
        msgIter = fsmInstance->fsmStateList.erase(msgIter);
    }

    (TD_VOID)pthread_mutex_destroy(&fsmInstance->instanceLock);

    FsmDelInstance(*fsmInstance);

    delete fsmInstance;
    fsmInstance = nullptr;
    return TD_SUCCESS;
}

TD_S32 STG_FSM_AddState(TD_MW_PTR stateMachine, const OtFsmState *state)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FSM_RETURN_IF_NULL(state);
    FSM_RETURN_IF_NULL(state->handlerCallback);
    FSM_RETURN_IF_NULL(state->enterCallback);
    FSM_RETURN_IF_NULL(state->exitCallback);
    FSM_RETURN_IF_NULL(state->priv);
    FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    std::string stateName(state->stateName);
    FSM_RETURN_IF_NULL(fsmInstance->stateMachine);

    FSM_LOCK(fsmInstance->instanceLock);
    FsmState *fsmState = FsmFindState(*fsmInstance, *state);
    if (fsmState != nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "state: %s already exist\n", state->stateName);
        FSM_UNLOCK(fsmInstance->instanceLock);
        return TD_FAILURE;
    }

    fsmState = new (std::nothrow) FsmState(state->handlerCallback, state->enterCallback, state->exitCallback,
        state->priv, stateName);
    if (fsmState == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "state new failed\n");
        FSM_UNLOCK(fsmInstance->instanceLock);
        return TD_FAILURE;
    }

    fsmInstance->fsmStateList.push_back(fsmState);

    TD_S32 ret = fsmInstance->stateMachine->AddState(*fsmState);
    FSM_UNLOCK(fsmInstance->instanceLock);
    return ret;
}

TD_S32 STG_FSM_RegMsgCallback(TD_MW_PTR stateMachine, STG_FSM_EventCallback eventCallback, TD_VOID *priv)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FSM_RETURN_IF_NULL(eventCallback);
    FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    FSM_RETURN_IF_NULL(fsmInstance->stateMachine);
    FSM_LOCK(fsmInstance->instanceLock);
    FsmOberver *observer = new (std::nothrow) FsmOberver(eventCallback, priv);
    if (observer == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "FsmOberver new failed\n");
        FSM_UNLOCK(fsmInstance->instanceLock);
        return TD_FAILURE;
    }
    TD_S32 ret = fsmInstance->stateMachine->RegisterObserver(*observer);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "stateMachine registerObserver failed\n");
        delete observer;
        FSM_UNLOCK(fsmInstance->instanceLock);
        return TD_FAILURE;
    }

    if (fsmInstance->fsmOberver != nullptr) {
        delete fsmInstance->fsmOberver;
    }

    fsmInstance->fsmOberver = observer;

    FSM_UNLOCK(fsmInstance->instanceLock);

    return TD_SUCCESS;
}

TD_S32 STG_FSM_SetInitState(TD_MW_PTR stateMachine, const OtFsmState *state)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FSM_RETURN_IF_NULL(state);

    FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    FSM_RETURN_IF_NULL(fsmInstance->stateMachine);
    FSM_LOCK(fsmInstance->instanceLock);
    FsmState *fsmState = FsmFindState(*fsmInstance, *state);
    if (fsmState == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "could not find state: %s \n", state->stateName);
        FSM_UNLOCK(fsmInstance->instanceLock);
        return TD_FAILURE;
    }

    TD_S32 ret = fsmInstance->stateMachine->SetInitialState(*fsmState);
    FSM_UNLOCK(fsmInstance->instanceLock);

    return ret;
}

TD_S32 STG_FSM_Start(TD_MW_PTR stateMachine)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    FSM_RETURN_IF_NULL(fsmInstance->stateMachine);
    FSM_LOCK(fsmInstance->instanceLock);
    TD_S32 ret = fsmInstance->stateMachine->Start();
    FSM_UNLOCK(fsmInstance->instanceLock);

    return ret;
}

TD_S32 STG_FSM_SendAsync(TD_MW_PTR stateMachine, const MsgInfo *msg, const TD_U64 delayUs)
{
    FSM_RETURN_IF_NULL(stateMachine);
    FSM_RETURN_IF_NULL(msg);
    const FsmInstanceCtx *fsmInstance = static_cast<FsmInstanceCtx *>(stateMachine);
    FSM_RETURN_IF_HANDLE_NOT_EXIST(FsmCheckInstanceExist, *fsmInstance);
    FSM_RETURN_IF_NULL(fsmInstance->stateMachine);
    return fsmInstance->stateMachine->Post(*msg, delayUs);
}
