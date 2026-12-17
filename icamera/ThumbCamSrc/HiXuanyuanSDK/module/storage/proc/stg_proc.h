/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STG_PROC_H
#define STG_PROC_H
#include "ss_storage.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

#define STG_PROC_DIR_NAME "storage"

typedef enum {
    STG_PROC_DURATION_TYPE_FSCHECK = 0x00,
    STG_PROC_DURATION_TYPE_FORMAT,
    STG_PROC_DURATION_TYPE_MOUNT,
    STG_PROC_DURATION_TYPE_BUTT
} StgProcDurationType;

typedef struct {
    TD_BOOL isValid;
    TD_MW_PTR stgInst;
    TD_CHAR partition[OT_STORAGE_PATH_LEN_MAX];
    OT_STORAGE_STATE_E curState;
    struct timeval fsCheckStartTime;
    struct timeval fmtStartTime;
    struct timeval mountStartTime;
    TD_U64 fsCheckDuration;
    TD_U64 formatDuration;
    TD_U64 mountDuration;
    TD_BOOL isFragmentSeverely;
    TD_BOOL isRunning;
} StgProcInstInfo;

typedef struct {
    TD_BOOL isValid;
    StgProcInstInfo instes[OT_STORAGE_INST_CNT_MAX];
} StgProcCtx;

TD_VOID STG_PROC_EnableInst(TD_MW_PTR inst, const TD_CHAR *partition);
TD_VOID STG_PROC_DisableInst(TD_MW_PTR inst);
TD_VOID STG_PROC_RefRunningState(TD_MW_PTR inst, TD_BOOL isRunning);
TD_VOID STG_PROC_RefCurState(TD_MW_PTR inst, OT_STORAGE_STATE_E state);
TD_VOID STG_PROC_SetStartTime(TD_MW_PTR inst, StgProcDurationType state);
TD_VOID STG_PROC_RefDuration(TD_MW_PTR inst, StgProcDurationType state);
TD_VOID STG_PROC_RefFragment(TD_MW_PTR inst, OT_STORAGE_FSTOOL_ERR_E err);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* _STG_PROC_H_ */
