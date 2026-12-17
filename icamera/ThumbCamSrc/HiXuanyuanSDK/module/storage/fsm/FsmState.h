/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 * Description: Defition of class
 * Create: 2012-12-22
 */
#ifndef FSM_STATE_H
#define FSM_STATE_H

#include <string>
#include "ot_mw_type.h"
#include "stg_fsm.h"
#include "OtState.h"

namespace Storage {
class FsmState : public OtState {
public:
    FsmState(STG_FSM_StateHandleEvent event, STG_FSM_StateEnter enter, STG_FSM_StateExit exit, TD_VOID *priv,
                 const std::string &name)
        : OtState(name), m_eventHandler(event), m_stateEnter(enter), m_stateExit(exit), m_privateDate(priv)
        {
        }

    virtual ~FsmState() {}

    TD_S32 HandleMessage(const MsgInfo &msg) const override
    {
        if (m_eventHandler == nullptr) {
            return TD_FAILURE;
        }
        return m_eventHandler(m_privateDate, &msg);
    }

    TD_S32 Enter() const override
    {
        if (m_stateEnter == nullptr) {
            return TD_FAILURE;
        }
        return m_stateEnter(m_privateDate, Name().c_str());
    }

    TD_S32 Exit() const override
    {
        if (m_stateExit == nullptr) {
            return TD_FAILURE;
        }
        return m_stateExit(m_privateDate, Name().c_str());
    }

private:
    STG_FSM_StateHandleEvent m_eventHandler {nullptr};
    STG_FSM_StateEnter m_stateEnter {nullptr};
    STG_FSM_StateExit m_stateExit {nullptr};
    TD_VOID *m_privateDate {nullptr};
};
};
#endif
