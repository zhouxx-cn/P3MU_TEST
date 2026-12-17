/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef STORAGE_DEVMONITOR_H
#define STORAGE_DEVMONITOR_H

#include "ot_mw_type.h"
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

TD_S32 STG_DEVMONITOR_Create(TD_MW_PTR devInfo, TD_MW_PTR devFSM, TD_MW_PTR *devMonitor);
TD_VOID STG_DEVMONITOR_Destroy(TD_MW_PTR devMonitor);
TD_S32 STG_DEVMONITOR_StopNotify(TD_MW_PTR devMonitor);
TD_S32 STG_DEVMONITOR_RestartNotify(TD_MW_PTR devMonitor);
TD_BOOL STG_DEVMONITOR_IsStopNotify(const TD_MW_PTR devMonitor);
TD_VOID STG_DEVMONITOR_ResumeNotify(TD_MW_PTR devMonitor);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* __STORAGE_DEVMONITOR_H__ */
