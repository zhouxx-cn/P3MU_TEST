/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "fsm_common.h"

#include <unistd.h>
#include <ctime>
#include <cstdio>
#include <climits>

namespace Storage {
const TD_U32 SEC2USEC = 1000000;
const TD_U16 USEC2NSEC = 1000;
const TD_U32 SEC2NSEC = 1000000000;

TD_U64 FsmGetCurTimeUs()
{
    struct timespec ts = { 0, 0 };

    (TD_VOID)clock_gettime(CLOCK_MONOTONIC, &ts);

    TD_U64 curT = (((TD_U64)ts.tv_sec) * SEC2USEC) + (((TD_U64)ts.tv_nsec) / USEC2NSEC);

    return curT;
}

TD_VOID FsmCondInitRelative(pthread_cond_t &cond)
{
#ifndef __LiteOs__
    pthread_condattr_t condAttr;
    (TD_VOID)pthread_condattr_init(&condAttr);

    (TD_VOID)pthread_condattr_setclock(&condAttr, CLOCK_MONOTONIC);
    (TD_VOID)pthread_cond_init(&cond, &condAttr);
#else
    (TD_VOID)pthread_cond_init(&cond, nullptr);
#endif
}

TD_S32 FsmCondTimewait(pthread_cond_t &cond, pthread_mutex_t &mutex, const TD_U32 delayUs)
{
    struct timespec ts = { 0, 0 };

#if !defined(__LiteOs__)
    (TD_VOID)clock_gettime(CLOCK_MONOTONIC, &ts);
#else
    ts.tv_sec = 0;
    ts.tv_nsec = 0;
#endif
    if (delayUs >= (UINT_MAX / USEC2NSEC)) {
        return TD_FAILURE;
    }

    TD_U32 delayNs = delayUs * USEC2NSEC;
    ts.tv_sec += (delayNs / SEC2NSEC);
    delayNs = delayNs % SEC2NSEC;

    if ((ts.tv_nsec + delayNs) > SEC2NSEC) {
        ts.tv_sec++;
        ts.tv_nsec = (ts.tv_nsec + delayNs) - SEC2NSEC;
    } else {
        ts.tv_nsec += delayNs;
    }

    return pthread_cond_timedwait(&cond, &mutex, &ts);
}
};
