/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STORAGE_DEVINFO_H
#define STORAGE_DEVINFO_H
#include "ss_storage.h"
#include "stg_dev.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

TD_S32 STG_DEVINFO_Create(TD_U8 portNo, TD_U8 errCountThr, const TD_CHAR *partionPath, TD_MW_PTR *devInfo);
TD_VOID STG_DEVINFO_Destroy(TD_MW_PTR devInfo);
TD_S32 STG_DEVINFO_GetEventInfo(TD_MW_PTR devInfo, StgDevEventInfo *eventInfo);
TD_S32 STG_DEVINFO_GetInfo(TD_MW_PTR devInfo, OT_STORAGE_DEV_INFO_S *stgDevInfo);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* __STORAGE_DEVINFO_H__ */
