/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: application common misc utils interface.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef SS_APPCOMM_UTIL_H
#define SS_APPCOMM_UTIL_H

#ifdef __LITEOS__
#include "asm/io.h"
#endif
#include "ot_appcomm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/* -------------------------Linux Specified Interface------------------------- */
td_s32 SS_Insmod(const td_char *path, const td_char *options);

td_s32 SS_Rmmod(const td_char *path);

/* -------------------------Common Interface------------------------- */
td_char *SS_RealPath(const td_char *inputPath, td_char *resolvedPath, td_u32 resolvedPathSize, td_bool fileExist);

td_s32 SS_PathIsDirectory(const td_char *path);

td_s32 SS_Rmdir(const td_char *path);

td_s32 SS_Mkdir(const td_char *path, mode_t mode);

td_s32 SS_System(const td_char *cmd);

td_s32 SS_Du(const td_char *path, td_u64 *kBytes);

td_s32 SS_Async(td_void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* SS_APPCOMM_UTIL_H */
