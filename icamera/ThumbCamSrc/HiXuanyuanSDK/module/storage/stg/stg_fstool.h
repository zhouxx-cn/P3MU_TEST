/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STORAGE_FSTOOL_H
#define STORAGE_FSTOOL_H

#include "ot_mw_type.h"
#include "ss_storage.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

typedef struct {
    TD_CHAR partitionPath[OT_STORAGE_PATH_LEN_MAX];
    TD_CHAR mountPath[OT_STORAGE_PATH_LEN_MAX];
} StgFstoolCfg;

typedef enum {
    STG_FS_STATE_CHECKING = 0x0,
    STG_FS_STATE_CHECK_FAILED,
    STG_FS_STATE_EXCEPTION,
    STG_FS_STATE_MOUNTED,
    STG_FS_STATE_MOUNT_FAILED,
    STG_FS_STATE_IDEL
} StgFsState;

TD_S32 STG_FSTOOL_Register(const OT_STORAGE_FS_TOOL_S *fsToolCtx);
TD_S32 STG_FSTOOL_Unregister(const TD_CHAR *fsType);

TD_S32 STG_FSTOOL_Create(const StgFstoolCfg *fsToolCfg, TD_MW_PTR *fsTool);
TD_VOID STG_FSTOOL_Destroy(TD_MW_PTR fsTool);
TD_VOID STG_FSTOOL_SetState(TD_MW_PTR fsTool, StgFsState fsState);
TD_VOID STG_FSTOOL_GetState(const TD_MW_PTR fsTool, StgFsState *fsState);
TD_S32 STG_FSTOOL_GetPartitionPath(TD_MW_PTR fsTool, TD_CHAR *path, TD_U32 pathLen);
TD_S32 STG_FSTOOL_GetInfo(TD_MW_PTR fsTool, OT_STORAGE_FS_INFO_S *fsInfo);
OT_STORAGE_FSTOOL_ERR_E STG_FSTOOL_Check(TD_MW_PTR fsTool, TD_MW_PTR storage);
TD_S32 STG_FSTOOL_Format(const TD_MW_PTR fsTool, const TD_CHAR *fsType, TD_U64 clusterSize);
TD_S32 STG_FSTOOL_Mount(TD_MW_PTR fsTool, TD_MW_PTR storage);
TD_S32 STG_FSTOOL_Umount(const TD_MW_PTR fsTool, TD_BOOL enableLog);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* __STORAGE_FSTOOL_H__ */

