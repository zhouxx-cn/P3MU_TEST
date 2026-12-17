/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: define file manager comm inner struct.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef FILEMNG_COMMON_H
#define FILEMNG_COMMON_H

#include "securec.h"
#include "ot_filemng_comm.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* rename module name */
#ifdef OT_MODULE
#undef OT_MODULE
#endif
#define OT_MODULE "FILEMNG"

/* disk state */
typedef enum {
    FILEMNG_DISK_STATE_NOT_AVAILABLE = 0,
    FILEMNG_DISK_STATE_AVAILABLE = 1,
    FILEMNG_DISK_STATE_SCAN_COMPLETED = 2,
    FILEMNG_DISK_STATE_BUTT
} FILEMNG_DiskState;

const td_char *FILEMNG_StrError(td_s32 errorCode);
td_s32 FILEMNG_CheckPath(const td_char *mntPath, const td_char *rootDir);
td_s32 FILEMNG_GetFileInfo(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo);
td_s32 FILEMNG_HideFile(const td_char *filePath, td_bool hide);
td_s32 FILEMNG_HideDir(const td_char *dirPath, td_bool hide);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of FILEMNG_COMMON_H */
