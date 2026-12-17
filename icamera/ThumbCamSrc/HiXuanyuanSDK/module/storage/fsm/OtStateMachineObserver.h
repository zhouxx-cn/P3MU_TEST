/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef OT_STATEMACHINE_OBSERVER_H
#define OT_STATEMACHINE_OBSERVER_H

#include "OtState.h"

namespace Storage {
class OtStateMachine;

class OtStateMachineObserver {
public:
    OtStateMachineObserver();
    virtual ~OtStateMachineObserver();
    virtual void OnEventHandled(const OtStateMachine &stateMachine, TD_S32 event, TD_S32 result) const = 0;
};
};
#endif
