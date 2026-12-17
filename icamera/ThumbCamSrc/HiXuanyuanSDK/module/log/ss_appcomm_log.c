/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2025. All rights reserved.
 * Description: appcomm log implementation.
 * Author: Software Develop Team
 * Create: 2018-1-10
 */
#include "ss_appcomm_log.h"
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <sys/time.h>
#include "securec.h"


#define LOG_US_PER_MS 1000
#define LOG_FD stdout

/* default maximum log level */
static OT_LOG_Level g_logLevel = OT_LOG_LEVEL_INFO_REF;
static td_bool g_logOn = TD_TRUE;
static td_bool g_logWithTime = TD_TRUE;
#ifdef SMP_LITEOS
static pthread_mutex_t g_logMutex = PTHREAD_MUTEX_INITIALIZER;
#endif

#ifdef WF3861LV100
/* fprintf/vfprintf is not available on wf3861l */
#define fprintf(fp, ...) printf(__VA_ARGS__)
#define vfprintf(fp, ...) vprintf(__VA_ARGS__)
#endif

td_void SS_LOG_Print(OT_LOG_Level level, const td_char *module, const td_char *func, td_u32 line,
    const td_char *fmt, ...)
{
    if ((g_logLevel < level) || (g_logOn != TD_TRUE)) {
        return;
    }
#ifdef SMP_LITEOS
    (td_void)pthread_mutex_lock(&g_logMutex);
#endif
    const td_char *logColor[OT_LOG_LEVEL_BUTT_REF] = {
        LIGHT_PURPLE "FATAL" NONE,
        "",
        LIGHT_RED "ERROR" NONE,
        YELLOW "WARN" NONE,
        LIGHT_GREEN "INFO" NONE,
        "DEBUG",
    };

    const td_char *moduleLocal = (module == TD_NULL) ? "" : module;
    const td_char *funcLocal = (func == TD_NULL) ? "" : func;

    if (g_logWithTime) {
        struct timeval tv;
        gettimeofday(&tv, TD_NULL);
        struct tm tm;
        localtime_r(&tv.tv_sec, &tm);
        fprintf(LOG_FD, NONE "[%02d:%02d:%02d:%03lld %s-%s]:%s[%u]:",
            tm.tm_hour, tm.tm_min, tm.tm_sec, (td_s64)tv.tv_usec / LOG_US_PER_MS,
            logColor[level], moduleLocal, funcLocal, line);
    } else {
        fprintf(LOG_FD, NONE "[%s-%s]:%s[%u]:", logColor[level], moduleLocal, funcLocal, line);
    }
    va_list args;
    va_start(args, fmt);
    vfprintf(LOG_FD, ((fmt == TD_NULL) ? "" : fmt), args);
    va_end(args);
#ifdef SMP_LITEOS
    (td_void)pthread_mutex_unlock(&g_logMutex);
#endif
    return;
}

td_void SS_LOG_Config(td_bool logOn, td_bool logWithTime, OT_LOG_Level level)
{
    if ((level < OT_LOG_LEVEL_FATAL_REF) || (level >= OT_LOG_LEVEL_BUTT_REF)) {
        printf("level is invalid\n");
        return;
    }
    g_logOn = (logOn == TD_FALSE) ? TD_FALSE : TD_TRUE;
    g_logWithTime = (logWithTime == TD_FALSE) ? TD_FALSE : TD_TRUE;
    g_logLevel = level;
}

td_void SS_LOG_PrintBlock(const td_u8 *dataBlock, td_u32 length)
{
    if (dataBlock == TD_NULL) {
        printf("block null\n");
        return;
    }
#define LOG_LINE_WIDTH 16
#define LOG_BYTE_WIDTH 3
    td_u32 i;
    td_char outStr[(LOG_LINE_WIDTH * LOG_BYTE_WIDTH) + 1] = {0};
    for (i = 0; i < length; i++) {
        (td_void)snprintf_truncated_s(&outStr[(i % LOG_LINE_WIDTH) * LOG_BYTE_WIDTH], (LOG_BYTE_WIDTH + 1), " %02X",
            dataBlock[i]);
        if ((i + 1) % LOG_LINE_WIDTH == 0) {
            printf("%s\n", outStr);
            (td_void)memset_s(outStr, sizeof(outStr), 0x00, sizeof(outStr));
        }
    }
    if ((i % LOG_LINE_WIDTH != 0) && (i != 0)) {
        printf("%s\n", outStr);
    }
    return;
}

