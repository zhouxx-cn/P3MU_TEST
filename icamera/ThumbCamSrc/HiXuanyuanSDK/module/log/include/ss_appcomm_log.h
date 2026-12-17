/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2021. All rights reserved.
 * Description: application common log header file.
 * Author: Software Develop Team
 * Create: 2017-12-13
 */
#ifndef SS_APPCOMM_LOG_H
#define SS_APPCOMM_LOG_H

#include "ot_type.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/* color log macro define */
#define NONE         "\033[m"
#define RED          "\033[0;32;31m"
#define LIGHT_RED    "\033[1;31m"
#define GREEN        "\033[0;32;32m"
#define LIGHT_GREEN  "\033[1;32m"
#define BLUE         "\033[0;32;34m"
#define LIGHT_BLUE   "\033[1;34m"
#define DARY_GRAY    "\033[1;30m"
#define CYAN         "\033[0;36m"
#define LIGHT_CYAN   "\033[1;36m"
#define PURPLE       "\033[0;35m"
#define LIGHT_PURPLE "\033[1;35m"
#define BROWN        "\033[0;33m"
#define YELLOW       "\033[1;33m"
#define LIGHT_GRAY   "\033[0;37m"
#define WHITE        "\033[1;37m"

/* log level define */
typedef enum {
    OT_LOG_LEVEL_FATAL_REF = 0, /* action must be taken immediately */
    OT_LOG_LEVEL_PRINT_REF,     /* print directly */
    OT_LOG_LEVEL_ERROR_REF,     /* error conditions */
    OT_LOG_LEVEL_WARNING_REF,   /* warning conditions */
    OT_LOG_LEVEL_INFO_REF,      /* informational */
    OT_LOG_LEVEL_DEBUG_REF,     /* debug-level */
    OT_LOG_LEVEL_BUTT_REF
} OT_LOG_Level;

td_void SS_LOG_Config(td_bool logOn, td_bool logWithTime, OT_LOG_Level level);

td_void SS_LOG_Print(OT_LOG_Level level, const td_char *module, const td_char *func, td_u32 line,
    const td_char *fmt, ...) __attribute__((format(printf, 5, 6)));

td_void SS_LOG_PrintBlock(const td_u8 *dataBlock, td_u32 length);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* End of #ifndef SS_APPCOMM_LOG_H */
