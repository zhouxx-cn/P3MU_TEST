/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2022-2022. All rights reserved.
 * Description: Outer definition for sys common
 * Author: Software Develop Team
 * Create: 2022-04-22
 */
#ifndef OT_MEDIA_SYS_COMM_DEFINE_H
#define OT_MEDIA_SYS_COMM_DEFINE_H

#include "ot_media_comm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

typedef struct {
    td_handle vcapPipeHdl;
    OT_MAPI_ViVpssMode viVpssMode;
} OT_MEDIA_ViVpssMode;

typedef struct {
    OT_MEDIA_ViVpssMode mode[OT_MEDIA_VCAP_DEV_MAX_CNT][OT_MEDIA_VCAPDEV_PIPE_MAX_CNT];
} OT_MEDIA_VivpssModeInfo;

typedef struct {
    td_u32 maxPoolCnt; /* maximum pools count, (0, SS_PDT_MEDIA_VB_MAX_POOLS] */
    struct {
        td_u64 blkSize; /* VB Block size */
        td_u32 blkCnt;  /* VB Block count */
        OT_MAPI_SYS_VbRemapMode remapMode;
    } commPool[OT_MEDIA_VBPOOLS_MAX_CNT];
} OT_MEDIA_VbCfg;

typedef struct {
    OT_MEDIA_VivpssModeInfo modeInfo;
    OT_MEDIA_VbCfg vbCfg;
    OT_MAPI_IspParamMode ispModPara;
} OT_MEDIA_SysCfg;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MEDIA_SYS_COMM_DEFINE_H */
