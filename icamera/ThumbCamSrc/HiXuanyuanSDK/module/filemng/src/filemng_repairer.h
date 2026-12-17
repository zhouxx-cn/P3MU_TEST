/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: file manager repairer function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef FILEMNG_REPAIRER_H
#define FILEMNG_REPAIRER_H

#include "filemng_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 FILEMNG_REPAIRER_Init(const OT_FILEMNG_RepairCfg *repairCfg);
td_s32 FILEMNG_REPAIRER_Backup(const td_char *srcFilePath);
td_s32 FILEMNG_REPAIRER_Repair(td_void);
td_void FILEMNG_REPAIRER_Deinit(td_void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of FILEMNG_REPAIRER_H */
