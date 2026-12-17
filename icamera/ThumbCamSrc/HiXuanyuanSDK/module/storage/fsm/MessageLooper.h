/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef MESSAGE_LOOPER_H
#define MESSAGE_LOOPER_H

#include <list>
#include <string>
#include "ot_mw_type.h"
#include "Message.h"
#include "MessageHandler.h"
#include "MMessagePool.h"

namespace Storage {
struct MsgEvent {
    MsgInfo *msg;
    TD_U64 whenUs;
};

class MessageLooper {
public:
    explicit MessageLooper(const std::string &name);
    TD_S32 Init(TD_U32 maxQueueSize, TD_U32 msgPayloadLen, std::string name);
    TD_S32 Deinit();
    virtual ~MessageLooper();
    TD_S32 RegisterHandler(MessageHandler &handler);
    TD_S32 Start();
    TD_S32 Stop();
    TD_S32 Send(const MsgInfo &msg);
    TD_S32 Post(const MsgInfo &msg, TD_U64 delayUs);
    void Dump();
    MessageLooper(const MessageLooper &) = delete;
    MessageLooper &operator=(const MessageLooper &) = delete;

private:
    static TD_VOID *Looper(TD_VOID *args);
    TD_VOID QueueHandlr();
    TD_VOID InsertQueue(MsgInfo &msg, TD_U64 delayUs);
    void LockHandler();
    void UnlockHandler();

private:
    MessageHandler *m_msgHandlr {nullptr};
    TD_BOOL m_isThreadRunning {TD_FALSE};
    std::list<MsgEvent> m_eventQueue;
    pthread_cond_t m_queueCondition;
    pthread_mutex_t m_queueLock;
    pthread_t m_loopThrd {0};
    std::string m_name;
    pthread_mutex_t m_handlerMutex;
    TD_BOOL m_isInited {TD_FALSE};
    MMessagePool *m_msgPool {nullptr};
};
};
#endif  // AVPLAY_MESSAGE_LOOPER_H
