/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#include "stg_devmonitor.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/prctl.h>
#include "securec.h"

#include "ot_mw_type.h"
#include "ss_log.h"
#include "stg_common.h"
#include "stg_dev.h"
#include "stg_devinfo.h"
#include "stg_devfsm.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif                                         /* __cplusplus */
#define STG_DEVMONITOR_SAMPLING_TIME 200000  // unit us
#define STG_DEVMONITOR_TIME_FACTOR  4

typedef struct {
    pthread_t monitorThd;
    TD_BOOL isDestroy;
    TD_BOOL isStopNotify;
    TD_BOOL isPauseNotify;
    TD_MW_PTR devInfo;
    TD_MW_PTR devFSM;
} DevMonitorCtx;

static TD_VOID *STG_DEVMONITOR_Routine(TD_VOID *arg)
{
    TD_BOOL isStateChange = TD_FALSE;
    StgDevState lastState = STG_DEV_STATE_IDEL;
    DevMonitorCtx *monitor = (DevMonitorCtx *)arg;
    StgDevEventInfo eventInfo;

    prctl(PR_SET_NAME, "mw_devmonitor", 0, 0, 0);

    while (!monitor->isDestroy) {
        TD_S32 ret = STG_DEVINFO_GetEventInfo(monitor->devInfo, &eventInfo);
        if (ret != TD_SUCCESS) {
            OT_LOG_ERR(MODULE_STORAGE, "get dev eventinfo failure, and ret:%x!\n", ret);
            ot_mw_usleep(STG_DEVMONITOR_SAMPLING_TIME / STG_DEVMONITOR_TIME_FACTOR);
            continue;
        }
        StgDevState curState = eventInfo.devState;
        if (!isStateChange) {
            isStateChange = (lastState != curState) ? TD_TRUE : TD_FALSE;
        }

        if (!monitor->isStopNotify && !monitor->isPauseNotify && isStateChange &&
            ((lastState != STG_DEV_STATE_UNPLUGGED) || (curState != STG_DEV_STATE_UNPLUGGED))) {
                // only this case send event.
                lastState = curState;
                isStateChange = TD_FALSE;
                monitor->isPauseNotify = TD_TRUE;
                StgDevEventInfo devEventInfo;
                devEventInfo.devState = eventInfo.devState;
                devEventInfo.errorCnt = 0;
                ret = STG_DEVFSM_SendEvent(monitor->devFSM, &devEventInfo);
                if (ret != TD_SUCCESS) {
                    OT_LOG_ERR(MODULE_STORAGE, "SendAsync failure, and ret:%x!\n", ret);
                }
        }

        if (eventInfo.errorCnt != 0) {
            // error happened, then send error event add.
            (TD_VOID)STG_DEVFSM_SendEvent(monitor->devFSM, &eventInfo);
        }
        if ((lastState != STG_DEV_STATE_CONNECTED) || (curState != STG_DEV_STATE_CONNECTED)) {
            // for quick detect sd card mounted, sleep less.
            ot_mw_usleep(STG_DEVMONITOR_SAMPLING_TIME / STG_DEVMONITOR_TIME_FACTOR);
        } else {
            // when at connected status, sleep more.
            ot_mw_usleep(STG_DEVMONITOR_SAMPLING_TIME);
        }
    }

    return NULL;
}

TD_S32 STG_DEVMONITOR_Create(TD_MW_PTR devInfo, TD_MW_PTR devFSM, TD_MW_PTR *devMonitor)
{
    if (devMonitor == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    DevMonitorCtx *monitor = (DevMonitorCtx *)malloc(sizeof(DevMonitorCtx));
    if (monitor == NULL) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = memset_s(monitor, sizeof(DevMonitorCtx), 0x00, sizeof(DevMonitorCtx));
    if (ret != EOK) {
        free(monitor);
        monitor = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    monitor->devInfo = devInfo;
    monitor->devFSM = devFSM;
    monitor->isDestroy = TD_FALSE;
    monitor->isStopNotify = TD_FALSE;
    monitor->isPauseNotify = TD_FALSE;
    *devMonitor = monitor;

    ret = pthread_create(&monitor->monitorThd, NULL, STG_DEVMONITOR_Routine, (TD_VOID *)(*devMonitor));
    if (ret != TD_SUCCESS) {
        *devMonitor = NULL;
        free(monitor);
        monitor = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    return TD_SUCCESS;
}

TD_VOID STG_DEVMONITOR_Destroy(TD_MW_PTR devMonitor)
{
    DevMonitorCtx *monitor = (DevMonitorCtx *)devMonitor;
    monitor->isStopNotify = TD_TRUE;
    monitor->isDestroy = TD_TRUE;
    (TD_VOID)pthread_join(monitor->monitorThd, NULL);
    free(monitor);
    monitor = NULL;
    return;
}

TD_S32 STG_DEVMONITOR_StopNotify(TD_MW_PTR devMonitor)
{
    DevMonitorCtx *monitor = (DevMonitorCtx *)devMonitor;
    if (monitor->isStopNotify) {
        return OT_ERR_STORAGE_PAUSED;
    }

    monitor->isStopNotify = TD_TRUE;
    return TD_SUCCESS;
}

TD_S32 STG_DEVMONITOR_RestartNotify(TD_MW_PTR devMonitor)
{
    DevMonitorCtx *monitor = (DevMonitorCtx *)devMonitor;
    if (!monitor->isStopNotify) {
        return OT_ERR_STORAGE_RUNNING;
    }

    monitor->isStopNotify = TD_FALSE;
    return TD_SUCCESS;
}

TD_BOOL STG_DEVMONITOR_IsStopNotify(const TD_MW_PTR devMonitor)
{
    const DevMonitorCtx *monitor = (const DevMonitorCtx *)devMonitor;
    return monitor->isStopNotify;
}

TD_VOID STG_DEVMONITOR_ResumeNotify(TD_MW_PTR devMonitor)
{
    DevMonitorCtx *monitor = (DevMonitorCtx *)devMonitor;
    monitor->isPauseNotify = TD_FALSE;
    return;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
