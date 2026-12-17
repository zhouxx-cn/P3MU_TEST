/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef FSMOBERVER_H
#define FSMOBERVER_H
#include <list>
#include <string>
#include "ot_mw_type.h"
#include "OtStateMachine.h"
#include "stg_fsm.h"

namespace Storage {
using Storage::OtStateMachineObserver;
using Storage::OtStateMachine;
using Storage::FsmState;

class FsmOberver : public OtStateMachineObserver {
public:
    FsmOberver(STG_FSM_EventCallback msgCallback, TD_VOID *priv)
        : m_eventCallback(msgCallback), m_privateDate(priv)
    {
    }

    ~FsmOberver()
    {
    }

    void OnEventHandled(const OtStateMachine &stateMachine, TD_S32 event, TD_S32 result) const override
    {
        const OtStateMachine *instance = &stateMachine;
        if (m_eventCallback != nullptr) {
            (TD_VOID)m_eventCallback(instance, m_privateDate, event, result);
        }
    }

private:
    STG_FSM_EventCallback m_eventCallback;
    TD_VOID *m_privateDate;
};
}
#endif
