/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "OtState.h"

#include <cstdio>

namespace Storage {
OtState::OtState(const std::string name) : m_name(name)
{
}

OtState::~OtState()
{
    m_transitionMap.clear();
}

OtState *OtState::FindTransition(const TD_S32 event)
{
    std::map<TD_S32, OtState *>::iterator it;

    it = m_transitionMap.find(event);
    if (it == m_transitionMap.end()) {
        return nullptr;
    }

    return it->second;
}

std::string OtState::Name() const
{
    return m_name;
}

bool OtState::operator==(const OtState &state) const
{
    if (m_name == state.Name()) {
        return true;
    } else {
        return false;
    }
}

TD_S32 OtState::Enter() const
{
    return 0;
}

TD_S32 OtState::Exit() const
{
    return 0;
}
};
