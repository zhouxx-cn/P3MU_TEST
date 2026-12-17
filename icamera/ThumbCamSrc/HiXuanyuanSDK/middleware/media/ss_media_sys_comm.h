/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2022-2023. All rights reserved.
 * Description: Outer definition for sys common
 * Author: Software Develop Team
 * Create: 2022-04-22
 */
#ifndef SS_MEDIA_SYS_COMM_H
#define SS_MEDIA_SYS_COMM_H

#include "ot_media_sys_comm_define.h"


#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 SS_MEDIA_Init(const OT_MEDIA_SysCfg *cfg);

td_s32 SS_MEDIA_Deinit(td_void);

td_s32 SS_MEDIA_GetSysCfg(OT_MEDIA_SysCfg *cfg);


#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_MEDIA_SYS_COMM_H */

