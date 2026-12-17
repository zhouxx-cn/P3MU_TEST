/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STORAGE_DEV_H
#define STORAGE_DEV_H
#include "ss_storage.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

typedef enum {
    STG_DEV_STATE_UNPLUGGED = 0x00,
    STG_DEV_STATE_CONNECTING,
    STG_DEV_STATE_CONNECTED,
    STG_DEV_STATE_CONNECT_FAIL,
    STG_DEV_STATE_IDEL
} StgDevState;

typedef struct {
    StgDevState devState;
    TD_U32 errorCnt;
} StgDevEventInfo;

typedef struct {
    TD_U8 devPortNo;
    TD_U8 devErrCountThr;
    TD_CHAR partitionPath[OT_STORAGE_PATH_LEN_MAX];
    TD_MW_PTR storage;
    TD_MW_PTR fsTool;
    OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange;
} StgDevCfg;

TD_S32 STG_DEV_Create(const StgDevCfg *devCfg, TD_MW_PTR *dev);
TD_VOID STG_DEV_Destroy(TD_MW_PTR dev);
TD_S32 STG_DEV_GetState(TD_MW_PTR dev, StgDevState *devState);
TD_S32 STG_DEV_GetInfo(TD_MW_PTR dev, OT_STORAGE_DEV_INFO_S *devInfo);
TD_S32 STG_DEV_PauseMonitor(TD_MW_PTR dev);
TD_S32 STG_DEV_ResumeMonitor(TD_MW_PTR dev);
TD_BOOL STG_DEV_IsPaused(const TD_MW_PTR dev);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* __STORAGE_DEV_H__ */
