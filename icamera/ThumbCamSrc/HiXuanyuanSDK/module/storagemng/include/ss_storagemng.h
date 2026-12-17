/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2023. All rights reserved.
 * Description: storagemng module struct and interface declaration
 * Author: Software Develop Team
 * Create: 2018-01-19
 */

#ifndef SS_STORAGEMNG_H
#define SS_STORAGEMNG_H

#include "ot_appcomm_ref_define.h"
#include "ss_fstool.h"
#include "ss_storage.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_STORAGEMNG_EINVAL OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_EINVAL)             /* invalid argument */
#define OT_STORAGEMNG_ENOTINIT OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_ENOINIT)          /* not inited */
#define OT_STORAGEMNG_EINITIALIZED OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_EINITIALIZED) /* re-initialized */
#define OT_STORAGEMNG_EINTER OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_EINTER)             /* internal error */
/* register event failed */
#define OT_STORAGEMNG_EREGISTER_EVENT OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_ERRNO_CUSTOM_BASE)
/* beyond maximum instance */
#define OT_STORAGEMNG_EMAXINSTANCE OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_ERRNO_CUSTOM_BASE + 1)
/* storage interface error */
#define OT_STORAGEMNG_ESTORAGE OT_REF_ERR_ID(OT_REF_MOD_STORAGEMNG, OT_ERRNO_CUSTOM_BASE + 2)

typedef enum {
    OT_EVENT_STORAGEMNG_DEV_UNPLUGED = OT_REF_EVENT_ID(OT_REF_MOD_STORAGEMNG, 0),
    OT_EVENT_STORAGEMNG_DEV_CONNECTING,
    OT_EVENT_STORAGEMNG_DEV_ERROR,
    OT_EVENT_STORAGEMNG_DEV_CONNECT_FAILED,
    OT_EVENT_STORAGEMNG_FS_CHECKING,
    OT_EVENT_STORAGEMNG_FS_CHECK_FAILED,
    OT_EVENT_STORAGEMNG_FS_EXCEPTION,
    OT_EVENT_STORAGEMNG_MOUNTED,
    OT_EVENT_STORAGEMNG_MOUNT_FAILED,
    OT_EVENT_STORAGEMNG_BUTT
} OT_STORAGEMNG_Event;

typedef enum {
    OT_STORAGEMNG_MEDIUM_TYPE_SD = 0,
    OT_STORAGEMNG_MEDIUM_TYPE_EMMC,
    OT_STORAGEMNG_MEDIUM_TYPE_BUTT
} OT_STORAGEMNG_MediumType;

typedef enum { /* fs type */
    OT_STORAGEMNG_FSTYPE_VFAT = 0,
    OT_STORAGEMNG_FSTYPE_EXFAT,
    OT_STORAGEMNG_FSTYPE_BUTT
} OT_STORAGEMNG_FsType;

typedef struct {
    td_char mntPath[OT_APPCOMM_MAX_PATH_LEN]; /* storage mounted path */
    td_char devPath[OT_APPCOMM_MAX_PATH_LEN]; /* storage device path */
    OT_STORAGEMNG_MediumType mediumType;
    td_u32 devPortNo; /* Device Port Number, such as 0 identifying board host port MCI0 */
} OT_STORAGEMNG_Cfg;

typedef struct {
    td_s32 (*formatPreProc)(const td_char *mntPath); /* format preproc callback */
} OT_STORAGEMNG_Callback;

td_s32 SS_STORAGEMNG_RegisterEvent(td_void);

td_s32 SS_STORAGEMNG_Create(const OT_STORAGEMNG_Cfg *cfg, const OT_STORAGEMNG_Callback *callback);

td_s32 SS_STORAGEMNG_Destroy(const td_char *mntPath);

td_s32 SS_STORAGEMNG_GetState(const td_char *mntPath, OT_STORAGE_STATE_E *state);

td_s32 SS_STORAGEMNG_GetFsInfo(const td_char *mntPath, OT_STORAGE_FS_INFO_S *fsInfo);

td_s32 SS_STORAGEMNG_GetDevInfo(const td_char *mntPath, OT_STORAGE_DEV_INFO_S *devInfo);

td_s32 SS_STORAGEMNG_SetFsType(const td_char *mntPath, OT_STORAGEMNG_FsType fsType);

td_s32 SS_STORAGEMNG_Format(const td_char *mntPath, OT_FSTOOL_FORMAT_MODE_E mode);

td_s32 SS_STORAGEMNG_Pause(const td_char *mntPath);

td_s32 SS_STORAGEMNG_Resume(const td_char *mntPath);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_STORAGEMNG_H */
