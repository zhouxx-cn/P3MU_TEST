/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: file manager marker function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef FILEMNG_MARKER_H
#define FILEMNG_MARKER_H

#include "filemng_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 FILEMNG_MARKER_Init(const td_char *topDirName);
td_s32 FILEMNG_MARKER_SetFlag(const td_char *fileName, td_u8 flag);
td_s32 FILEMNG_MARKER_GetFlag(const td_char *fileName, td_u8 *flag);
td_s32 FILEMNG_MARKER_CleanFlag(const td_char *fileName);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of FILEMNG_REPAIRER_H */