/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2026. All rights reserved.
 */
#include "OtStateMachine.h"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/prctl.h>
#include "fsm_common.h"

namespace Storage {
OtStateMachine::OtStateMachine() : m_looper(nullptr), m_currentState(nullptr), m_observer(nullptr), m_running(false)
{
    m_allStates.clear();
}

TD_S32 OtStateMachine::Deinit()
{
    TD_S32 ret = Stop();
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "Stop err !\n");
    }
    m_allStates.clear();
    if (m_looper != nullptr) {
        ret = m_looper->Deinit();
        if (ret != TD_SUCCESS) {
            OT_LOG_ERR(MOD_NAME_FSM, "m_looper->Deinit err !\n");
        }
        delete m_looper;
        m_looper = nullptr;
    }
    return TD_SUCCESS;
}

TD_S32 OtStateMachine::Init(const TD_U32 maxQueueSize, const TD_U32 maxMsgPayloadSize, const std::string &smName)
{
    if (m_looper != nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "OtStateMachine::Init is init already !\n");
        return TD_SUCCESS;
    }
    m_running = TD_FALSE;
    m_looper = new (std::nothrow) MessageLooper(smName);
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "fail to create MessageLooper !\n");
        return TD_FAILURE;
    }
    if (m_looper->Init(maxQueueSize, maxMsgPayloadSize, smName) != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "MessageLooper init error !\n");
        goto LOOPER_DEL;
    }
    if (m_looper->RegisterHandler(*this) != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "fail to RegisterHandler !\n");
        goto LOOPER_DEINIT;
    }
    return TD_SUCCESS;

LOOPER_DEINIT:
    (TD_VOID)m_looper->Deinit();
LOOPER_DEL:
    delete m_looper;
    m_looper = nullptr;
    return TD_FAILURE;
}

OtStateMachine::~OtStateMachine()
{
    (TD_VOID)Deinit();
}

TD_S32 OtStateMachine::AddState(OtState &state)
{
    if (m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "can't addState when running\n");
        return TD_FAILURE;
    }
    if (!StateExist(state)) {
        m_allStates.push_back(&state);
    } else {
        OT_LOG_ERR(MOD_NAME_FSM, "state already exist\n");
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

TD_S32 OtStateMachine::RegisterObserver(OtStateMachineObserver &observer)
{
    if (m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "can't registerObserver when running\n");
        return TD_FAILURE;
    }
    m_observer = &observer;
    return TD_SUCCESS;
}

TD_S32 OtStateMachine::SetInitialState(OtState &state)
{
    if (m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "can't set initstae when running\n");
        return TD_FAILURE;
    }

    if (StateExist(state)) {
        m_currentState = &state;
    } else {
        OT_LOG_ERR(MOD_NAME_FSM, "init state not exist:%s\n", state.Name().c_str());
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

void OtStateMachine::Transition(OtState &nextState)
{
    if (m_currentState == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "m_currentState == nullptr n");
        return;
    }
    if (StateExist(nextState)) {
        (TD_VOID)m_currentState->Exit();
        (TD_VOID)nextState.Enter();
        m_currentState = &nextState;
    } else {
        OT_LOG_ERR(MOD_NAME_FSM, "transition state not exist:%s\n", nextState.Name().c_str());
    }
}

TD_S32 OtStateMachine::Start()
{
    if (m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "already running\n");
        return TD_FAILURE;
    }
    if (m_currentState == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "initstate not set\n");
        return TD_FAILURE;
    }
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
        return TD_FAILURE;
    }
    m_currentState->Enter();
    TD_S32 ret = m_looper->Start();
    if (ret != TD_SUCCESS) {
        return TD_FAILURE;
    }
    m_running = TD_TRUE;
    return TD_SUCCESS;
}

TD_S32 OtStateMachine::Stop()
{
    TD_S32 ret = TD_SUCCESS;
    if (m_running) {
        if (m_looper == nullptr) {
            OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
            return TD_FAILURE;
        }
        ret = m_looper->Stop();
        if (m_currentState != nullptr) {
            m_currentState->Exit();
        }
        m_running = false;
    }
    return ret;
}

TD_S32 OtStateMachine::Send(const MsgInfo &msg) const
{
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
        return TD_FAILURE;
    }
    return m_looper->Send(msg);
}

TD_S32 OtStateMachine::Send(const TD_S32 what) const
{
    MsgInfo msg;
    msg.what = what;
    msg.arg1 = 0;
    msg.arg2 = 0;
    msg.msgData = nullptr;
    msg.msgDataLen = 0;
    msg.isNeedReply = TD_FALSE;
    msg.privDate = nullptr;
    msg.msgCallback = nullptr;
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
        return TD_FAILURE;
    }
    return m_looper->Send(msg);
}

TD_S32 OtStateMachine::Post(const MsgInfo &msg, const TD_U64 delayUs) const
{
    if (!m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "post fail: FSM stoped\n");
        return TD_FAILURE;
    }
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
        return TD_FAILURE;
    }
    return m_looper->Post(msg, delayUs);
}

TD_S32 OtStateMachine::Post(const TD_S32 what, const TD_U64 delayUs) const
{
    MsgInfo msg;
    msg.what = what;
    msg.arg1 = 0;
    msg.arg2 = 0;
    msg.msgData = nullptr;
    msg.msgDataLen = 0;
    msg.isNeedReply = TD_FALSE;  // no requirement to reply by now, should check it in the future
    msg.privDate = nullptr;
    msg.msgCallback = nullptr;
    if (!m_running) {
        OT_LOG_ERR(MOD_NAME_FSM, "post fail: FSM stoped\n");
        return TD_FAILURE;
    }
    if (m_looper == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "mlooper is nullptr !\n");
        return TD_FAILURE;
    }
    return m_looper->Post(msg, delayUs);
}

TD_S32 OtStateMachine::OnMessageReceived(const MsgInfo &msg)
{
    if (m_currentState == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "initstate not set\n");
        return TD_FAILURE;
    }
    TD_S32 ret = m_currentState->HandleMessage(msg);
    if (ret == TD_SUCCESS) {
        OtState *nextState = m_currentState->FindTransition(msg.what);
        if (nextState != nullptr) {
            Transition(*nextState);
        }
    }

    if (m_observer != nullptr) {
        m_observer->OnEventHandled(*this, msg.what, ret);
    }
    return ret;
}

bool OtStateMachine::StateExist(const OtState &state)
{
    std::vector<OtState *>::iterator it;

    for (it = m_allStates.begin(); it != m_allStates.end(); ++it) {
        if (((*it) == (&state)) || ((*it)->Name() == state.Name())) {
            return true;
        }
    }
    return false;
}
};
