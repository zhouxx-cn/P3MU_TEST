/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "MessageLooper.h"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstring>
#include <iterator>
#include <sys/prctl.h>
#include <cerrno>

#include "fsm_common.h"

namespace Storage {

const TD_U32 MSGLOOPER_EMPTY_WAIT_TIME_US = 200 * 1000; /* empty wait time is 200 ms, namely 200 * 1000 us */

const char * const MODULE_MSGLOOPER = "MessageLooper";

MessageLooper::MessageLooper(const std::string &name) : m_name(name)
{
    m_eventQueue.clear();
}

MessageLooper::~MessageLooper()
{
    (TD_VOID)Deinit();
}

TD_S32 MessageLooper::Deinit()
{
    TD_S32 ret = TD_SUCCESS;
    if (m_isInited) {
        ret = Stop();
        if (ret != TD_SUCCESS) {
            OT_LOG_ERR(MODULE_MSGLOOPER, "MessageLooper Stop error\n");
        }
        m_eventQueue.clear();
        delete m_msgPool;
        m_msgPool = nullptr;
        (TD_VOID)pthread_mutex_destroy(&m_handlerMutex);
        (TD_VOID)pthread_cond_destroy(&m_queueCondition);
        (TD_VOID)pthread_mutex_destroy(&m_queueLock);
        m_isInited = TD_FALSE;
    }
    return ret;
}

TD_S32 MessageLooper::Init(const TD_U32 maxQueueSize, const TD_U32 msgPayloadLen, const std::string name)
{
    if (m_isInited) {
        return TD_SUCCESS;
    }
    TD_S32 ret = pthread_mutex_init(&m_handlerMutex, nullptr);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "pthread_mutex_init m_handlerMutex error\n");
        return TD_FAILURE;
    }
    ret = pthread_mutex_init(&m_queueLock, nullptr);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "pthread_mutex_init m_queueLock error\n");
        goto MUTEX_DEL;
    }
    FsmCondInitRelative(m_queueCondition);
    m_msgPool = new (std::nothrow) MMessagePool(name);
    if (m_msgPool == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "create m_msgPool faileld\n");
        goto COND_DEL;
    }
    if (m_msgPool->Init(maxQueueSize, msgPayloadLen) != TD_SUCCESS) {
        goto DEL_MSGPOOL;
    }
    m_isInited = TD_TRUE;
    return TD_SUCCESS;

DEL_MSGPOOL:
    delete m_msgPool;
    m_msgPool = nullptr;
COND_DEL:
    (TD_VOID)pthread_cond_destroy(&m_queueCondition);
    (TD_VOID)pthread_mutex_destroy(&m_queueLock);
MUTEX_DEL:
    (TD_VOID)pthread_mutex_destroy(&m_handlerMutex);
    return TD_FAILURE;
}

TD_S32 MessageLooper::RegisterHandler(MessageHandler &handler)
{
    if (m_isThreadRunning) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "looper be in running, do not support reg handlr\n");
        return TD_FAILURE;
    }
    m_msgHandlr = &handler;
    return TD_SUCCESS;
}

TD_VOID *MessageLooper::Looper(TD_VOID *args)
{
    MessageLooper *looper = static_cast<MessageLooper *>(args);
    if (looper == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "looper is null\n");
        return nullptr;
    }
    looper->QueueHandlr();
    return nullptr;
}

TD_S32 MessageLooper::Start()
{
    if (m_isThreadRunning) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "looper already be running\n");
        return TD_SUCCESS;
    }

    if (m_msgHandlr == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "no message handlr be registered\n");
        return TD_FAILURE;
    }

    m_isThreadRunning = TD_TRUE;
    TD_S32 ret = pthread_create(&m_loopThrd, nullptr, Looper, this);
    if (ret != 0) {
        OT_LOG_ERR(MODULE_MSGLOOPER,
            "pthread_create failed %d\n", ret);
        m_isThreadRunning = TD_FALSE;
        return TD_FAILURE;
    }

    return TD_SUCCESS;
}

TD_S32 MessageLooper::Stop()
{
    TD_S32 ret = TD_SUCCESS;
    if (m_isThreadRunning) {
        FSM_LOCK(m_queueLock);
        m_isThreadRunning = TD_FALSE;
        (TD_VOID)pthread_cond_broadcast(&m_queueCondition);
        FSM_UNLOCK(m_queueLock);

        (TD_VOID)pthread_join(m_loopThrd, nullptr);

        m_isThreadRunning = TD_FALSE;

        FSM_LOCK(m_queueLock);
        if (!m_eventQueue.empty()) {
            OT_LOG_ERR(MODULE_MSGLOOPER,
                "%s have msg in queue, could not stop error\n", m_name.c_str());
            ret = TD_FAILURE;
        }
        FSM_UNLOCK(m_queueLock);
    }
    if (m_msgPool != nullptr) {
        m_msgPool->Dump();
    }
    return ret;
}

TD_VOID MessageLooper::QueueHandlr()
{
    (TD_VOID)prctl(PR_SET_NAME, m_name.c_str(), 0, 0, 0);

    while (m_isThreadRunning) {
        FSM_LOCK(m_queueLock);
        if (!m_isThreadRunning) { // must check value again inside lock
            OT_LOG_INFO(MODULE_MSGLOOPER, "%s will stop\n", m_name.c_str());
            FSM_UNLOCK(m_queueLock);
            break;
        }
        if (m_eventQueue.empty()) {
            (TD_VOID)FsmCondTimewait(m_queueCondition, m_queueLock, MSGLOOPER_EMPTY_WAIT_TIME_US);
            FSM_UNLOCK(m_queueLock);
            continue;
        }

        TD_U64 whenUs = (*m_eventQueue.begin()).whenUs;
        TD_U64 nowUs = FsmGetCurTimeUs();
        if (whenUs > nowUs) {
            TD_U32 delayUs = static_cast<TD_U32>(whenUs - nowUs);
            TD_S32 ret = FsmCondTimewait(m_queueCondition, m_queueLock, delayUs);
            if ((ret != ETIMEDOUT) && (ret != TD_SUCCESS)) {
                OT_LOG_INFO(MODULE_MSGLOOPER, "FSM_Cond_Timewait err: %d\n", ret);
            }
            FSM_UNLOCK(m_queueLock);
            continue;
        }

        MsgEvent event = *m_eventQueue.begin();
        (TD_VOID)m_eventQueue.erase(m_eventQueue.begin());

        FSM_UNLOCK(m_queueLock);

        LockHandler();
        if ((m_msgHandlr == nullptr) || (m_msgPool == nullptr)) {
            OT_LOG_ERR(MODULE_MSGLOOPER, "msghandler or m_msgPool is null\n");
            UnlockHandler();
            break;
        }
        (TD_VOID)m_msgHandlr->OnMessageReceived(*(event.msg));
        UnlockHandler();

        // statemachine.post() set isNeedReply=TD_FALSE, for there is no requirment by now.
        if (event.msg->isNeedReply && event.msg->msgCallback != nullptr) {
            event.msg->msgCallback(event.msg->privDate);
        }
        (TD_VOID)m_msgPool->PutMsg(*(event.msg));
    }
}

TD_S32 MessageLooper::Send(const MsgInfo &msg)
{
    LockHandler();
    if (m_msgHandlr == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "no message handlr be registered\n");
        UnlockHandler();
        return TD_FAILURE;
    }
    TD_S32 ret = m_msgHandlr->OnMessageReceived(msg);
    UnlockHandler();

    return ret;
}

TD_S32 MessageLooper::Post(const MsgInfo &msg, const TD_U64 delayUs)
{
    if (!m_isThreadRunning) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "post failed, looper is stoped\n");
        return TD_FAILURE;
    }
    if (m_msgPool == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "msgPool is null\n");
        return TD_FAILURE;
    }
    MsgInfo *msgInfo = m_msgPool->GetMsg(msg);
    if (msgInfo == nullptr) {
        OT_LOG_ERR(MODULE_MSGLOOPER, "getMsg err\n");
        return TD_FAILURE;
    }

    msgInfo->isNeedReply = TD_FALSE;
    InsertQueue(*msgInfo, delayUs);

    return TD_SUCCESS;
}

TD_VOID MessageLooper::InsertQueue(MsgInfo &msg, const TD_U64 delayUs)
{
    TD_U64 curUs = FsmGetCurTimeUs();
    TD_U64 whenUs = (delayUs > 0) ? (curUs + delayUs) : curUs;

    FSM_LOCK(m_queueLock);

    MsgEvent event {&msg, whenUs};

    if (m_eventQueue.empty()) {
        m_eventQueue.push_back(event);
        FSM_COND_SIGNAL(m_queueCondition);
    } else {
        std::list<MsgEvent>::iterator it = m_eventQueue.begin();
        while ((it != m_eventQueue.end()) && ((*it).whenUs <= whenUs)) {
            ++it;
        }

        (TD_VOID)m_eventQueue.insert(it, event);

        if (it == m_eventQueue.begin()) {
            FSM_COND_SIGNAL(m_queueCondition);
        }
    }

    FSM_UNLOCK(m_queueLock);
}
void MessageLooper::Dump()
{
    FSM_LOCK(m_queueLock);

    OT_LOG_INFO(MODULE_MSGLOOPER,
        "looper[%s], msg cnt: %zd \n", m_name.c_str(), m_eventQueue.size());
    std::list<MsgEvent>::iterator it = m_eventQueue.begin();
    while (it != m_eventQueue.end()) {
        OT_LOG_INFO(MODULE_MSGLOOPER,
            "msg id[%d], handleWhen[%llu]\n", it->msg->what, it->whenUs);
        ++it;
    }
    FSM_UNLOCK(m_queueLock);
    if (m_msgPool != nullptr) {
        m_msgPool->Dump();
    }
}

void MessageLooper::LockHandler()
{
    (TD_VOID)pthread_mutex_lock(&m_handlerMutex);
}

void MessageLooper::UnlockHandler()
{
    (TD_VOID)pthread_mutex_unlock(&m_handlerMutex);
}
};
