/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef MMESSAGE_POOL_H
#define MMESSAGE_POOL_H
#include <list>
#include <string>
#include <pthread.h>
#include "ot_mw_type.h"
#include "Message.h"

namespace Storage {
struct MsgPrivateInfo {
    TD_BOOL isReplied;
    MsgInfo *replyMsg;
    TD_BOOL isCondErr;
};

class MMessagePool {
public:
    explicit MMessagePool(const std::string &name);
    ~MMessagePool();
    TD_S32 Init(const TD_U32 msgNum, const TD_U32 msgPayloadLen);
    MsgInfo *GetMsg(const MsgInfo &msg);
    TD_S32 PutMsg(MsgInfo &msg);
    TD_VOID Dump();

private:
    TD_S32 Deinit(TD_VOID);
    TD_S32 MallocMemPool(const TD_U32 msgNum, const TD_U32 msgPayloadLen);
    TD_VOID FreeMemPool();

private:
    std::list<MsgInfo *> m_msgFreeList;
    std::list<MsgInfo *> m_msgBusyList;
    TD_U32 m_maxMsgNum {0};
    TD_U32 m_maxMsgPayloadLen {0};
    std::string m_name;
    MsgInfo *m_msgMemList {nullptr};
    MsgPrivateInfo *m_msgPrivList {nullptr};
    TD_U8 *m_msgPayloadList {nullptr};
    pthread_mutex_t m_listLock;
    TD_BOOL m_isInit {TD_FALSE};
};
}
#endif
