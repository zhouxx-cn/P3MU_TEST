/**
 * @file xrs_log.h
 * @brief xrssdk 内部日志宏
 *
 * 通过 XRS_LOG_LEVEL 宏控制输出级别：
 *   XRS_LOG_LEVEL_ERR  (0) 仅错误
 *   XRS_LOG_LEVEL_WARN (1) 错误 + 警告（默认）
 *   XRS_LOG_LEVEL_INFO (2) 错误 + 警告 + 信息
 *   XRS_LOG_LEVEL_DBG  (3) 全部
 */
#ifndef __XRS_LOG_H_
#define __XRS_LOG_H_

#if 0
#include <stdio.h>

#ifndef XRS_LOG_LEVEL
#define XRS_LOG_LEVEL 2
#endif

#define XRS_LOG_LEVEL_ERR 0
#define XRS_LOG_LEVEL_WARN 1
#define XRS_LOG_LEVEL_INFO 2
#define XRS_LOG_LEVEL_DBG 3

#if XRS_LOG_LEVEL >= XRS_LOG_LEVEL_ERR
#define XRS_LOG_E(fmt, ...) fprintf(stderr, "[XRS][ERR] " fmt, ##__VA_ARGS__)
#else
#define XRS_LOG_E(fmt, ...)                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)
#endif

#if XRS_LOG_LEVEL >= XRS_LOG_LEVEL_WARN
#define XRS_LOG_W(fmt, ...) fprintf(stderr, "[XRS][WARN] " fmt, ##__VA_ARGS__)
#else
#define XRS_LOG_W(fmt, ...)                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)
#endif

#if XRS_LOG_LEVEL >= XRS_LOG_LEVEL_INFO
#define XRS_LOG_I(fmt, ...) fprintf(stderr, "[XRS][INFO] " fmt, ##__VA_ARGS__)
#else
#define XRS_LOG_I(fmt, ...)                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)
#endif

#if XRS_LOG_LEVEL >= XRS_LOG_LEVEL_DBG
#define XRS_LOG_D(fmt, ...) fprintf(stderr, "[XRS][DBG] " fmt, ##__VA_ARGS__)
#else
#define XRS_LOG_D(fmt, ...)                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)
#endif

#else

#include "LogManager.h"

#define XRS_LOG_E(format...) LOG_E(LOG_MODULE_XRSSDK, format)
#define XRS_LOG_W(format...) LOG_W(LOG_MODULE_XRSSDK, format)
#define XRS_LOG_I(format...) LOG_I(LOG_MODULE_XRSSDK, format)
#define XRS_LOG_D(format...) LOG_D(LOG_MODULE_XRSSDK, format)

#endif /* if 0 */

#endif /* __XRS_LOG_H_ */
