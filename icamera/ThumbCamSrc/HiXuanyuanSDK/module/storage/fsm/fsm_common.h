/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef FSM_COMMON_H
#define FSM_COMMON_H

#include <cstdarg>
#include <pthread.h>
#include "ot_mw_type.h"
#include "ss_log.h"

namespace Storage {
const char * const MOD_NAME_FSM = "FSM";
#define FSM_RETURN_IF_NULL(condition)                                                               \
    do {                                                                                        \
        if ((condition) == nullptr) {                                                              \
            OT_LOG_ERR(MOD_NAME_FSM, " is NULL error \n" );                    \
            return TD_FAILURE;                                                                  \
        }                                                                                       \
    } while (0)

#define FSM_RETURN_IF_HANDLE_NOT_EXIST(checkFunc, handle)                  \
    do {                                                           \
        if (!checkFunc((handle))) {                                  \
            OT_LOG_ERR(MOD_NAME_FSM, "invalid FSM handle not exist \n"); \
            return TD_FAILURE;                                     \
        }                                                          \
    } while (0)

#define FSM_LOCK(mutex)                   \
    do {                                  \
        (void)pthread_mutex_lock(&(mutex)); \
    } while (0)

#define FSM_UNLOCK(mutex)                   \
    do {                                    \
        (void)pthread_mutex_unlock(&(mutex)); \
    } while (0)

#define FSM_COND_WAIT(cond, mutex)              \
    do {                                        \
        (void)pthread_cond_wait(&(cond), &(mutex)); \
    } while (0)

#define FSM_COND_SIGNAL(cond)             \
    do {                                  \
        (void)pthread_cond_signal(&(cond)); \
    } while (0)

TD_U64 FsmGetCurTimeUs();

TD_VOID FsmCondInitRelative(pthread_cond_t &cond);

TD_S32 FsmCondTimewait(pthread_cond_t &cond, pthread_mutex_t &mutex, const TD_U32 delayUs);
};
#endif /* FSM_COMMON_H */
