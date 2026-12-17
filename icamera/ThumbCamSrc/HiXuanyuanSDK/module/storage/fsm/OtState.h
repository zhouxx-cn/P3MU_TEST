/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef OT_STATE_H
#define OT_STATE_H

#include <vector>
#include <string>
#include <map>
#include "Message.h"

namespace Storage {
class OtState {
public:
    explicit OtState(const std::string name);
    virtual ~OtState();

    virtual OtState *FindTransition(const TD_S32 event);

    virtual TD_S32 HandleMessage(const MsgInfo &msg) const = 0;

    virtual TD_S32 Enter() const;

    virtual TD_S32 Exit() const;

    std::string Name() const;

    bool operator==(const OtState &state) const;

    friend class OtStateMachine;

private:
    std::map<TD_S32, OtState *> m_transitionMap;
    std::string m_name;
};
};

#endif  // OT_STATE_H
