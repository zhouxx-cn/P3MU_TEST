/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef FSM_MESSAGE_H
#define FSM_MESSAGE_H

#include "ot_mw_type.h"

typedef TD_VOID (*MsgCallback)(TD_VOID *privDate);

typedef struct {
    TD_S32 what;
    TD_U32 arg1;
    TD_U32 arg2;
    TD_VOID *msgData;
    TD_U32 msgDataLen;
    TD_BOOL isNeedReply;
    MsgCallback msgCallback;
    TD_VOID *privDate;
} MsgInfo;

#endif  // __FSM_MESSAGE_H__
