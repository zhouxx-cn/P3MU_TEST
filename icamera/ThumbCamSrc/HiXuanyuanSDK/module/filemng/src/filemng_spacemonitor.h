/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2021. All rights reserved.
 * Description: file manager space monitor function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef FILEMNG_SPACEMONITOR_H
#define FILEMNG_SPACEMONITOR_H

#include "filemng_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* define full flag mask */
#define SPACEMONITOR_MASK_ENOUGH 0x000
#define SPACEMONITOR_MASK_TOTALFULL 0x001
#define SPACEMONITOR_MASK_MOVIEFULL 0x010
#define SPACEMONITOR_MASK_EMRFULL 0x100

/* callback function for cover file object */
typedef td_s32 (*FILEMNG_SPACEMONITOR_Cover)(td_u32 fullFlag);
#ifdef CONFIG_FILEMNG_DTCF
typedef td_void (*FILEMNG_SPACEMONITOR_GetRatioSpace)(td_u32 *movieSpace, td_u32 *emrSpace);
#endif

typedef struct {
    td_char mntPath[OT_APPCOMM_MAX_PATH_LEN];
    td_u32 warningStage;
    td_u32 guaranteedStage;
    td_u32 interval;
    td_u32 maxCheckDelay;
    FILEMNG_SPACEMONITOR_Cover cover;
#ifdef CONFIG_FILEMNG_DTCF
    td_u8 sharePercent;
    FILEMNG_SPACEMONITOR_GetRatioSpace getRatioSpace;
#endif
} FILEMNG_SpaceMonitorCfg;

td_s32 FILEMNG_SPACEMONITOR_Create(const FILEMNG_SpaceMonitorCfg *cfg);
td_s32 FILEMNG_SPACEMONITOR_Destroy(td_void);
td_s32 FILEMNG_SPACEMONITOR_JudgeStage(td_u64 realUsedSize);
td_s32 FILEMNG_SPACEMONITOR_CheckSpace(td_void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of FILEMNG_SPACEMONITOR_H */
