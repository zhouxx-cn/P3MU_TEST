/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: application common define
 * Author: Software Develop Team
 * Create: 2017-12-12
 */

#ifndef OT_APPCOMM_DEFINE_H
#define OT_APPCOMM_DEFINE_H

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <sys/param.h>
#include <errno.h>
#include <sys/stat.h>
#include "ot_type.h"
#include "ss_appcomm_log.h"
#include "ot_appcomm_errno_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/* Invalid FD */
#define OT_APPCOMM_U32_INVALID_VAL 0xffffffff
#define OT_APPCOMM_U8_INVALID_VAL 0xff
#define OT_APPCOMM_FD_INVALID_VAL (-1)

/* General String Length */
#define OT_APPCOMM_COMM_STR_LEN 64

#define OT_APPCOMM_MAX_PATH_LEN 128

#define OT_APPCOMM_MAX_FILENAME_LEN 64

/* Maximum memory size that can be malloc */
#define OT_APPCOMM_MAX_MALLOC_SIZE 0x2000000UL /* 32 MByte */

#define USEC_TO_TIMESPEC(usec, sec, nsec) do { \
    (sec) = (time_t)((usec) / 1000000LL); /* 1 sec = 1000000 usec */ \
    (nsec) = (td_slong)(((usec) % 1000000LL) * 1000LL); /* 1 usec = 1000 nsec */ \
} while (0)

#ifndef ATTRIB_UNUSED
#define ATTRIB_UNUSED __attribute__((unused))
#endif

/* ----------------------------Log---------------------------------- */
/* module name, canbe redefined in module */
#ifndef OT_MODULE
#define OT_MODULE ""
#endif

#ifdef CONFIG_REF_DEBUG_LOG_ON
#define OT_LOG_LEVEL OT_LOG_LEVEL_DEBUG_REF
#else
#define OT_LOG_LEVEL OT_LOG_LEVEL_ERROR_REF
#endif

/* general log macro define */
#define MLOGF(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_FATAL_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#define MLOGP(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_PRINT_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#define MLOGE(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_ERROR_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#define TRACE MLOGP("this is a trace.\n")
#ifdef CONFIG_REF_DEBUG_LOG_ON
#define MLOGW(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_WARNING_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#define MLOGI(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_INFO_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#define MLOGD(fmt, args...) SS_LOG_Print(OT_LOG_LEVEL_DEBUG_REF, OT_MODULE, __FUNCTION__, __LINE__, fmt, ##args)
#else
#define MLOGW(fmt, args...)
#define MLOGI(fmt, args...)
#define MLOGD(fmt, args...)
#endif

/* ----------------------------------------------------------------- */
#define OT_APPCOMM_RETURN_IF_PTR_NULL(p, errCode) do { \
    if ((p) == TD_NULL) { \
        MLOGE("pointer[%s] is null\n", #p); \
        return (errCode); \
    } \
} while (0)

#define OT_APPCOMM_RETURN_IF_EXPR_FALSE(expr, errCode) do { \
    if (!(expr)) { \
        MLOGE("expr[%s] false\n", #expr); \
        return (errCode); \
    } \
} while (0)

#define OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE(expr, errCode, errString) do { \
    if (!(expr)) { \
        MLOGE("[%s] failed\n", (errString)); \
        return (errCode); \
    } \
} while (0)

#define OT_APPCOMM_LOG_AND_GOTO_IF_EXPR_FALSE(expr, label, errString) do { \
    if (!(expr)) { \
        MLOGE("[%s] failed\n", (errString)); \
        goto label; \
    } \
} while (0)

#define OT_APPCOMM_RETURN_IF_FAIL(ret, errCode) do { \
    if ((ret) != TD_SUCCESS) { \
        MLOGE("Error Code: [0x%08X]\n\n", (ret)); \
        return (errCode); \
    } \
} while (0)

#define OT_APPCOMM_LOG_IF_FAIL(ret, errString) do { \
        if ((ret) != TD_SUCCESS) { \
            MLOGE("[%s] failed[0x%08X]\n", (errString), (ret)); \
        }                                                       \
    } while (0)

#define OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, errCode, errString) do { \
    if ((ret) != TD_SUCCESS) { \
        MLOGE("[%s] failed[0x%08X]\n", (errString), (ret)); \
        return (errCode); \
    } \
} while (0)

#define OT_APPCOMM_LOG_IF_EXPR_FALSE(expr, errString) do { \
    if (!(expr)) { \
        MLOGE("[%s] failed\n", (errString)); \
    } \
} while (0)

#define OT_APPCOMM_LOG_ERRCODE_IF_EXPR_FALSE(expr, errCode, errString) do { \
    if (!(expr)) { \
            MLOGE("[%s] failed[0x%08X]\n", (errString), (errCode)); \
        } \
    } while (0)

#define OT_APPCOMM_CHECK_RANGE(value, min, max) (((value) <= (max) && (value) >= (min)) ? 1 : 0)
static inline td_bool OT_APPCOMM_CheckRange(td_s32 value, td_s32 min, td_s32 max)
{
    return (((value) <= (max) && (value) >= (min)) ? TD_TRUE : TD_FALSE);
}
#define OT_APPCOMM_SAFE_FREE(p) do { \
    if ((p) != TD_NULL) { \
        free(p); \
        (p) = TD_NULL; \
    } \
} while (0)

#define OT_APPCOMM_ALIGN(value, base) (((base) > 0) ? (((value) + (base) - 1) / (base) * (base)) : (value))

/* strcmp enum string and value */
static inline td_s32 OT_APPCOMM_STRCMP_ENUM(const td_char* enumStr, const td_char* enumValue)
{
    return strncmp(enumStr, enumValue, OT_APPCOMM_COMM_STR_LEN);
}

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
#endif

#ifndef SWAP
#define SWAP(a, b) ((a) = (a) + (b), (b) = (a) - (b), (a) = (a) - (b))
#endif

/* -------------------------Mutex Lock------------------------------ */
#define OT_MUTEX_INIT_LOCK(mutex) do { \
    (td_void)pthread_mutex_init(&(mutex), TD_NULL); \
} while (0)
#define OT_MUTEX_LOCK(mutex) do { \
    (td_void)pthread_mutex_lock(&(mutex)); \
} while (0)
#define OT_MUTEX_UNLOCK(mutex) do { \
    (td_void)pthread_mutex_unlock(&(mutex)); \
} while (0)
#define OT_MUTEX_DESTROY(mutex) do { \
    (td_void)pthread_mutex_destroy(&(mutex)); \
} while (0)

/* ----------------------------Cond--------------------------------- */
#ifndef __LITEOS__
#define OT_COND_INIT(cond) do { \
    pthread_condattr_t condAttr; \
    (td_void)pthread_condattr_init(&condAttr); \
    (td_void)pthread_condattr_setclock(&condAttr, CLOCK_MONOTONIC); \
    (td_void)pthread_cond_init(&(cond), &condAttr); \
    (td_void)pthread_condattr_destroy(&condAttr); \
} while (0)
#define OT_COND_TIMEDWAIT(cond, mutex, usec) do { \
    struct timespec ts = {0}; \
    USEC_TO_TIMESPEC(usec, ts.tv_sec, ts.tv_nsec); \
    struct timespec cur = {0}; \
    (td_void)clock_gettime(CLOCK_MONOTONIC, &cur); \
    ts.tv_sec += cur.tv_sec; \
    ts.tv_nsec += cur.tv_nsec; \
    (td_void)pthread_cond_timedwait(&(cond), &(mutex), &ts); \
} while (0)
#define OT_COND_TIMEDWAIT_WITH_RETURN(cond, mutex, usec, ret) do { \
    struct timespec ts = {0}; \
    USEC_TO_TIMESPEC(usec, ts.tv_sec, ts.tv_nsec); \
    struct timespec cur = {0}; \
    (td_void)clock_gettime(CLOCK_MONOTONIC, &cur); \
    ts.tv_sec += cur.tv_sec; \
    ts.tv_nsec += cur.tv_nsec; \
    ret = pthread_cond_timedwait(&(cond), &(mutex), &ts); \
} while (0)
#else
#define OT_COND_INIT(cond) do { \
    (td_void)pthread_cond_init(&(cond), TD_NULL); \
} while (0)
#define OT_COND_TIMEDWAIT(cond, mutex, usec) do { \
    struct timespec ts = {0}; \
    USEC_TO_TIMESPEC(usec, ts.tv_sec, ts.tv_nsec); \
    (td_void)pthread_cond_timedwait(&(cond), &(mutex), &ts); \
} while (0)
#define OT_COND_TIMEDWAIT_WITH_RETURN(cond, mutex, usec, ret) do { \
    struct timespec ts = {0}; \
    USEC_TO_TIMESPEC(usec, ts.tv_sec, ts.tv_nsec); \
    ret = pthread_cond_timedwait(&(cond), &(mutex), &ts); \
} while (0)
#endif

#define OT_COND_WAIT(cond, mutex) do { \
    (td_void)pthread_cond_wait(&(cond), &(mutex)); \
} while (0)
#define OT_COND_SIGNAL(cond) do { \
    (td_void)pthread_cond_signal(&(cond)); \
} while (0)
#define OT_COND_DESTROY(cond) do { \
    (td_void)pthread_cond_destroy(&(cond)); \
} while (0)

/* -------------------------EventId--------------------------------- */
/* app event id base : [28bit~31bit] unique */
#define OT_APPCOMM_EVENTID_BASE 0x10000000L

/*
 * app event id define rule | base(4bit) | subsystem(8bit) | module(8bit) | event(12bit) |
 * subsystem : unique in system
 * module    : unique in subsystem
 * event     : unique in module
 */
#ifdef WF3861LV100
#define OT_APPCOMM_EVENTID_DEFINE(module, event) ((td_u32)((OT_APPCOMM_EVENTID_BASE) | ((module) << 20) | (event)))
#else
#define OT_APPCOMM_EVENTID_DEFINE(subsystem, module, event) \
    ((td_u32)((OT_APPCOMM_EVENTID_BASE) | ((subsystem) << 20) | ((module) << 12) | (event)))
#endif

/* -------------------------Usleep---------------------------------- */
static inline td_void SS_Usleep(td_u32 usec)
{
    struct timespec requst, remain;
    USEC_TO_TIMESPEC(usec, remain.tv_sec, remain.tv_nsec);
    td_s32 ret;
    do {
        requst = remain;
        ret = nanosleep(&requst, &remain);
    } while (ret == -1 && errno == EINTR);
}

static inline td_void *SS_SafeMalloc(size_t size, td_bool initialized)
{
    if ((size == 0) || (size > OT_APPCOMM_MAX_MALLOC_SIZE)) {
        return TD_NULL;
    }
    if (initialized == TD_TRUE) {
        return calloc(1, size);
    } else {
        return malloc(size);
    }
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* End of #ifndef OT_APPCOMM_DEFINE_H */
