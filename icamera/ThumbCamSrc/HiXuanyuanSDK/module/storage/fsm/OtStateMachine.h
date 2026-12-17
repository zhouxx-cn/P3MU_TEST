/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef OT_STATEMACHINE_H
#define OT_STATEMACHINE_H

#include <vector>
#include <queue>
#include <pthread.h>

#include "OtState.h"
#include "OtStateMachineObserver.h"
#include "MessageLooper.h"


namespace Storage {
class OtStateMachine : public MessageHandler {
public:
    OtStateMachine();

    TD_S32 Init(const TD_U32 maxQueueSize, const TD_U32 maxMsgPayloadSize, const std::string &smName);

    TD_S32 Deinit();

    virtual ~OtStateMachine() final;

    TD_S32 AddState(OtState &state);

    TD_S32 SetInitialState(OtState &state);

    TD_S32 RegisterObserver(OtStateMachineObserver &observer);

    TD_S32 Start(void);

    TD_S32 Stop(void);

    /* handled immediately */
    TD_S32 Send(const MsgInfo &msg) const;

    /* handled immediately */
    TD_S32 Send(const TD_S32 what) const;

    /* handled async */
    TD_S32 Post(const MsgInfo &msg, const TD_U64 delayUs) const;

    /* handled async */
    TD_S32 Post(const TD_S32 what, const TD_U64 delayUs) const;

private:
    TD_S32 OnMessageReceived(const MsgInfo &msg) override;
    bool StateExist(const OtState &state);
    void Transition(OtState &nextState);

private:
    MessageLooper *m_looper {nullptr};
    OtState *m_currentState {nullptr};
    std::vector<OtState *> m_allStates;
    OtStateMachineObserver *m_observer {nullptr};
    bool m_running {false};
};
};
#endif
