/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: head file of record manager define
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_DEFINE_H
#define RECORDMNG_DEFINE_H

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define RECMNG_SEC_TO_MSEC 1000
#define RECMNG_SEC_TO_USEC 1000000

#define RECMNG_MSEC_TO_USEC 1000
#define RECMNG_MSEC_TO_NSEC 1000000

#define RECMNG_TIMEOUT_USEC 25000000

#define RECMNG_KBIT_TO_BIT 10

#define RECMNG_RETURN_IF_NOT_INIT()     \
    do {                                \
        if (!g_isRecmngInitialized) {   \
            MLOGE("RecMng not init\n"); \
            return OT_RECMNG_ENOINIT;   \
        }                               \
    } while (0)

#define RECMNG_RETURN_IF_TASK_NOT_CREATE(idx, used)                                 \
    do {                                                                            \
        if (!(used)) {                                                              \
            MLOGE("Task handle[%u] has been destroyed or not been created\n", idx); \
            return OT_RECMNG_EINVAL;                                                \
        }                                                                           \
    } while (0)

#define RECMNG_RETURN_IF_TASK_HDL_INVALID(idx)       \
    do {                                             \
        if ((idx) >= OT_RECMNG_MAX_TASK_CNT) {       \
            MLOGE("Invalid Task handle[%u]\n", idx); \
            return OT_RECMNG_EINVAL;                 \
        }                                            \
    } while (0)

#define RECMNG_RETURN_WITHOUT_ERRCODE_IF_FAIL(ret, errcode) \
    do {                                                    \
        if ((ret) != TD_SUCCESS) {                          \
            MLOGE("Error Code[0x%08X]\n\n", errcode);       \
            return;                                         \
        }                                                   \
    } while (0)

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_DEFINE_H */

