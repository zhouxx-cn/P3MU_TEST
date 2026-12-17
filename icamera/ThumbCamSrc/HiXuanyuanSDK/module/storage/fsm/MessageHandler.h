/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef FSM_MESSAGE_HANDLER_H
#define FSM_MESSAGE_HANDLER_H

#include "ot_mw_type.h"
#include "Message.h"

namespace Storage {
class MessageHandler {
public:
    MessageHandler() {};
    virtual TD_S32 OnMessageReceived(const MsgInfo &msg) = 0;
    virtual ~MessageHandler() {};

private:
    MessageHandler(const MessageHandler &);
    MessageHandler &operator=(const MessageHandler &);
};
}
#endif  // FSM_MESSAGE_HANDLER_H