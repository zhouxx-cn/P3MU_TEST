/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "MMessagePool.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <climits>

#include "securec.h"
#include "fsm_common.h"

namespace Storage {
const TD_S8 DEFAULT_MSG_ID = -1;

MMessagePool::MMessagePool(const std::string &name) : m_name(name)
{
    m_msgFreeList.clear();
    m_msgBusyList.clear();
}

MMessagePool::~MMessagePool()
{
    (TD_VOID)Deinit();
}

TD_S32 MMessagePool::Init(const TD_U32 msgNum, const TD_U32 msgPayloadLen)
{
    if (m_isInit == TD_TRUE) {
        OT_LOG_ERR(MOD_NAME_FSM, "MMessagePool has inited\n");
        return TD_SUCCESS;
    }
    if ((msgNum == 0) || (msgPayloadLen == 0)) {
        OT_LOG_ERR(MOD_NAME_FSM, "msgpool init msgNum or msgPayloadLen 0 err\n");
        return TD_FAILURE;
    }
    if ((msgNum >= (SIZE_MAX / msgPayloadLen)) || (msgNum >= (SIZE_MAX / sizeof(MsgInfo))) ||
        (msgNum >= (SIZE_MAX / sizeof(MsgPrivateInfo)))) {
        OT_LOG_ERR(MOD_NAME_FSM, "interger malloc overflow\n");
        return TD_FAILURE;
    }
    if (pthread_mutex_init(&m_listLock, nullptr) != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "pthread_mutex_init err\n");
        return TD_FAILURE;
    }

    if (MallocMemPool(msgNum, msgPayloadLen) != TD_SUCCESS) {
        OT_LOG_ERR(MOD_NAME_FSM, "MallocMemPool err\n");
        (TD_VOID)pthread_mutex_destroy(&m_listLock);
        return TD_FAILURE;
    }

    for (TD_U32 i = 0; i < msgNum; i++) {
        m_msgMemList[i].msgData = (msgPayloadLen > 0) ?
            static_cast<TD_VOID *>(&m_msgPayloadList[(i * msgPayloadLen)]) : nullptr;
        m_msgMemList[i].privDate = static_cast<TD_VOID *>(&m_msgPrivList[i]);
        m_msgMemList[i].what = DEFAULT_MSG_ID;
        m_msgFreeList.push_back(&m_msgMemList[i]);
    }

    m_maxMsgNum = msgNum;
    m_maxMsgPayloadLen = msgPayloadLen;
    m_isInit = TD_TRUE;
    return TD_SUCCESS;
}

TD_S32 MMessagePool::Deinit()
{
    if (m_isInit != TD_TRUE) {
        OT_LOG_INFO(MOD_NAME_FSM, "MMessagePool not inited\n");
        return TD_SUCCESS;
    }
    if (!m_msgBusyList.empty()) {
        OT_LOG_ERR(MOD_NAME_FSM,
            "pool: %s: %d msgs not released\n", m_name.c_str(), (TD_U32)m_msgBusyList.size());
    }

    if (m_msgFreeList.size() != m_maxMsgNum) {
        OT_LOG_ERR(MOD_NAME_FSM, "free msg size not same with inited\n");
    }

    std::list<MsgInfo *>::iterator msgIter = m_msgFreeList.begin();
    while (msgIter != m_msgFreeList.end()) {
        msgIter = m_msgFreeList.erase(msgIter);
    }
    m_msgFreeList.clear();
    m_msgBusyList.clear();
    FreeMemPool();
    (TD_VOID)pthread_mutex_destroy(&m_listLock);
    m_isInit = TD_FALSE;
    return TD_SUCCESS;
}


MsgInfo *MMessagePool::GetMsg(const MsgInfo &msg)
{
    MsgInfo *msgInfo = nullptr;

    if (msg.msgDataLen > m_maxMsgPayloadLen) {
        OT_LOG_ERR(MOD_NAME_FSM, "getMsg input msg len: %d large than maxlen: %d\n",
            msg.msgDataLen, m_maxMsgPayloadLen);
        return nullptr;
    }

    FSM_LOCK(m_listLock);

    std::list<MsgInfo *>::iterator msgIter = m_msgFreeList.begin();
    if (msgIter != m_msgFreeList.end()) {
        msgInfo = *msgIter;

        if ((msgInfo->privDate == nullptr) ||
            (memset_s(msgInfo->privDate, sizeof(MsgPrivateInfo), 0x00, sizeof(MsgPrivateInfo)) != EOK)) {
            OT_LOG_ERR(MOD_NAME_FSM, "memset_s failed\n");
            FSM_UNLOCK(m_listLock);
            return nullptr;
        }

        msgInfo->what = msg.what;
        msgInfo->arg1 = msg.arg1;
        msgInfo->arg2 = msg.arg2;

        if ((msg.msgDataLen > 0) && (msg.msgData != nullptr) && (msgInfo->msgData != nullptr)) {
            if (memcpy_s(msgInfo->msgData, m_maxMsgPayloadLen, msg.msgData, msg.msgDataLen) != EOK) {
                OT_LOG_ERR(MOD_NAME_FSM, "memcpy_s failed\n");
                FSM_UNLOCK(m_listLock);
                return nullptr;
            }
            msgInfo->msgDataLen = msg.msgDataLen;
        }

        (TD_VOID)m_msgFreeList.erase(msgIter);
    }

    if (msgInfo == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "pool: %s is empty, left size: %zd busy size: %zd\n",
            m_name.c_str(), m_msgFreeList.size(), m_msgBusyList.size());
        FSM_UNLOCK(m_listLock);
        return nullptr;
    }

    m_msgBusyList.push_back(msgInfo);

    FSM_UNLOCK(m_listLock);

    return msgInfo;
}

TD_S32 MMessagePool::PutMsg(MsgInfo &msg)
{
    TD_BOOL isFound = TD_FALSE;

    FSM_LOCK(m_listLock);

    std::list<MsgInfo *>::iterator msgIter = m_msgBusyList.begin();
    for (; msgIter != m_msgBusyList.end(); ++msgIter) {
        MsgInfo *msgInfo = *msgIter;
        if (msgInfo == &msg) {
            isFound = TD_TRUE;
            break;
        }
    }

    if (!isFound) {
        OT_LOG_ERR(MOD_NAME_FSM, "pool: %s putMsg invalid msg\n", m_name.c_str());
        FSM_UNLOCK(m_listLock);
        return TD_FAILURE;
    }

    (TD_VOID)m_msgBusyList.erase(msgIter);

    msg.what = DEFAULT_MSG_ID;

    m_msgFreeList.push_back(&msg);

    FSM_UNLOCK(m_listLock);
    return TD_SUCCESS;
}

TD_VOID MMessagePool::Dump()
{
    FSM_LOCK(m_listLock);
    OT_LOG_INFO(MOD_NAME_FSM, "pool: %s, free msg: %zd, busy msg: %zd\n",
        m_name.c_str(), m_msgFreeList.size(), m_msgBusyList.size());
    std::list<MsgInfo *>::iterator msgIter = m_msgBusyList.begin();
    for (; msgIter != m_msgBusyList.end(); ++msgIter) {
        OT_LOG_INFO(MOD_NAME_FSM, "msg id: %d\n", (*msgIter)->what);
    }
    FSM_UNLOCK(m_listLock);
}

TD_S32 MMessagePool::MallocMemPool(const TD_U32 msgNum, const TD_U32 msgPayloadLen)
{
    if (msgPayloadLen > 0 && msgNum > UINT_MAX / msgPayloadLen) {
        OT_LOG_ERR(MOD_NAME_FSM, "msgPayloadLen * msgNum overflow\n");
        return TD_FAILURE;
    }
    if (sizeof(MsgInfo) > 0 && msgNum > UINT_MAX / sizeof(MsgInfo)) {
        OT_LOG_ERR(MOD_NAME_FSM, "sizeof(MsgInfo) * msgNum overflow\n");
        return TD_FAILURE;
    }
    if (sizeof(MsgPrivateInfo) > 0 && msgNum > UINT_MAX / sizeof(MsgPrivateInfo)) {
        OT_LOG_ERR(MOD_NAME_FSM, "sizeof(MsgPrivateInfo) * msgNum overflow\n");
        return TD_FAILURE;
    }

    m_msgPayloadList = static_cast<TD_U8 *>(malloc(msgPayloadLen * msgNum));
    if (m_msgPayloadList == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "alloc msg payload list size failed\n");
        return TD_FAILURE;
    }

    m_msgMemList = static_cast<MsgInfo *>(malloc(sizeof(MsgInfo) * msgNum));
    if (m_msgMemList == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "alloc msg list num: %u failed\n", msgNum);
        free(m_msgPayloadList);
        m_msgPayloadList = nullptr;
        return TD_FAILURE;
    }

    m_msgPrivList = static_cast<MsgPrivateInfo *>(malloc(sizeof(MsgPrivateInfo) * msgNum));
    if (m_msgPrivList == nullptr) {
        OT_LOG_ERR(MOD_NAME_FSM, "alloc msg private list num: %u failed\n", msgNum);
        free(m_msgMemList);
        m_msgMemList = nullptr;
        free(m_msgPayloadList);
        m_msgPayloadList = nullptr;
        return TD_FAILURE;
    }

    if ((memset_s(m_msgPrivList, sizeof(MsgPrivateInfo) * msgNum, 0x00, (sizeof(MsgPrivateInfo) * msgNum)) != EOK) ||
        (memset_s(m_msgPayloadList, msgPayloadLen * msgNum, 0x00, (msgPayloadLen * msgNum)) != EOK) ||
        (memset_s(m_msgMemList, sizeof(MsgInfo) * msgNum, 0x00, (sizeof(MsgInfo) * msgNum)) != EOK)) {
        OT_LOG_ERR(MOD_NAME_FSM, "memset_s failed\n");
        free(m_msgPrivList);
        m_msgPrivList = nullptr;
        free(m_msgMemList);
        m_msgMemList = nullptr;
        free(m_msgPayloadList);
        m_msgPayloadList = nullptr;
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

TD_VOID MMessagePool::FreeMemPool()
{
    if (m_msgPrivList != nullptr) {
        free(m_msgPrivList);
        m_msgPrivList = nullptr;
    }

    if (m_msgPayloadList != nullptr) {
        free(m_msgPayloadList);
        m_msgPayloadList = nullptr;
    }

    if (m_msgMemList != nullptr) {
        free(m_msgMemList);
        m_msgMemList = nullptr;
    }
}
};
