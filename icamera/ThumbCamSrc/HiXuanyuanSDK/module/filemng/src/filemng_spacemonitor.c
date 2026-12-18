/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: file manager space monitor function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */
#include "filemng_spacemonitor.h"
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <sys/prctl.h>
#include "eventhub.h"
#include "eventhub_events.h"
#ifdef CONFIG_FILEMNG_DTCF
#include "ss_filemng_dtcf.h"
#endif
#include "ss_storagemng.h"


#define SPACEMONITOR_DEFAULT_INVL 1

typedef struct {
    pthread_t pid;
    pthread_mutex_t checkMutex;
    pthread_cond_t checkCond;
    pthread_mutex_t delayMutex;
    pthread_cond_t delayCond;
    td_u32 fullFlag; /* 0x000:space enough;0x001:total space full;0x010:movie space full;0x100:emr movie space full */
    td_bool waitCheckCondFlag;
    struct timespec lastTime;
#ifdef CONFIG_FILEMNG_DTCF
    td_u32 movieSpace;
    td_u32 emrSpace;
#endif
} FILEMNG_SpaceMonitorStatus;

typedef struct {
    FILEMNG_SpaceMonitorCfg config;
    FILEMNG_SpaceMonitorStatus status;
    pthread_mutex_t mutex;
} FILEMNG_SpaceMonitorCtx;

static FILEMNG_SpaceMonitorCtx g_context = {
    .status = {
        .pid = 0,
        .checkMutex = PTHREAD_MUTEX_INITIALIZER,
        .delayMutex = PTHREAD_MUTEX_INITIALIZER,
        .fullFlag = 0,
        .waitCheckCondFlag = TD_FALSE,
        .lastTime = { .tv_sec = 0 },
#ifdef CONFIG_FILEMNG_DTCF
        .movieSpace = 0,
        .emrSpace = 0,
#endif
    },
    .mutex = PTHREAD_MUTEX_INITIALIZER,
};

#ifdef CONFIG_FILEMNG_DTCF
static td_void FILEMNG_SPACEMONITOR_CheckMovie(td_u32 totalSize)
{
    if ((g_context.status.movieSpace + g_context.config.warningStage) >=
        (g_context.config.sharePercent * totalSize / 100U)) { /* 100: calculate the percentage */
        g_context.status.fullFlag |= SPACEMONITOR_MASK_MOVIEFULL;
        MLOGW("movie space full(used:%u warning:%u ratio:%u)\n", g_context.status.movieSpace,
            g_context.config.warningStage,
            (g_context.config.sharePercent * totalSize / 100U)); /* 100: calculate the percentage */
    } else {
        g_context.status.fullFlag = g_context.status.fullFlag & ~SPACEMONITOR_MASK_MOVIEFULL;
    }
}

static td_void FILEMNG_SPACEMONITOR_CheckEmr(td_u32 totalSize)
{
    if ((g_context.status.emrSpace + g_context.config.warningStage) >=
        ((100U - g_context.config.sharePercent) * totalSize / 100U)) { /* 100: calculate the percentage */
        g_context.status.fullFlag |= SPACEMONITOR_MASK_EMRFULL;
        MLOGW("emr movie space full(used:%u warning:%u ratio:%u)\n", g_context.status.emrSpace,
            g_context.config.warningStage,
            ((100U - g_context.config.sharePercent) * totalSize / 100U)); /* 100: calculate the percentage */
    } else {
        g_context.status.fullFlag = g_context.status.fullFlag & ~SPACEMONITOR_MASK_EMRFULL;
    }
}

static td_void FILEMNG_SPACEMONITOR_CheckRatio(td_u32 totalSize)
{
    if ((g_context.config.sharePercent != 0) && (g_context.config.getRatioSpace != TD_NULL)) {
        /* ratio mode */
        g_context.config.getRatioSpace(&g_context.status.movieSpace, &g_context.status.emrSpace);
        FILEMNG_SPACEMONITOR_CheckMovie(totalSize);
        FILEMNG_SPACEMONITOR_CheckEmr(totalSize);
    }
}
#endif

static td_void FILEMNG_SPACEMONITOR_CheckTotal(td_u32 availableSize)
{
    if (availableSize < g_context.config.warningStage) {
        g_context.status.fullFlag |= SPACEMONITOR_MASK_TOTALFULL;
        MLOGW("total space full(warning:%u free:%u)\n", g_context.config.warningStage, availableSize);
    } else {
        g_context.status.fullFlag = g_context.status.fullFlag & ~SPACEMONITOR_MASK_TOTALFULL;
    }
}

static td_bool FILEMNG_SPACEMONITOR_IsNeedCover(eventhub_event_t *event)
{
    OT_STORAGE_FS_INFO_S fsInfo;
    if (SS_STORAGEMNG_GetFsInfo(g_context.config.mntPath, &fsInfo) != TD_SUCCESS) {
        MLOGE("SS_STORAGEMNG_GetFsInfo fail.\n");
        return TD_FALSE;
    }
#ifdef CONFIG_FILEMNG_DTCF
    FILEMNG_SPACEMONITOR_CheckRatio((td_u32)(fsInfo.u64TotalSize >> 20U)); /* shift right 20 bit, Byte to MB */
#endif
    FILEMNG_SPACEMONITOR_CheckTotal((td_u32)(fsInfo.u64AvailableSize >> 20U)); /* shift right 20 bit, Byte to MB */
    if (g_context.status.fullFlag != SPACEMONITOR_MASK_ENOUGH) {
        if (g_context.config.guaranteedStage >= g_context.config.warningStage &&
            g_context.config.guaranteedStage > 0) {
            return TD_TRUE;
        } else {
            event->event_id = EVENTHUB_EV_FILEMNG_SPACE_FULL;
            eventhub_publish(event);
        }
    } else {
        if (event->event_id != EVENTHUB_EV_FILEMNG_SPACE_ENOUGH) {
            event->event_id = EVENTHUB_EV_FILEMNG_SPACE_ENOUGH;
            eventhub_publish(event);
        }
    }
    return TD_FALSE;
}

static td_void *FILEMNG_SPACEMONITOR_SpaceCheckThread(td_void *data)
{
    prctl(PR_SET_NAME, "SpaceMonitor", 0, 0, 0);
    eventhub_event_t event;
    eventhub_event_init(&event, EVENTHUB_EV_FILEMNG_SPACE_ENOUGH);
    td_u32 checkDelay = g_context.config.maxCheckDelay;
    while (1) {
        OT_MUTEX_LOCK(g_context.mutex);
        if (g_context.config.interval == 0) {
            g_context.status.waitCheckCondFlag = TD_TRUE;
            OT_MUTEX_UNLOCK(g_context.mutex);
            break;
        }
        if ((FILEMNG_SPACEMONITOR_IsNeedCover(&event) == TD_TRUE) && (g_context.config.cover != TD_NULL)) {
#ifdef CONFIG_FILEMNG_DTCF
            OT_MUTEX_UNLOCK(g_context.mutex);
            td_s32 ret = g_context.config.cover(g_context.status.fullFlag);
            OT_MUTEX_LOCK(g_context.mutex);
            if (ret == TD_SUCCESS) {
                checkDelay = g_context.config.maxCheckDelay;
                OT_MUTEX_UNLOCK(g_context.mutex);
                continue;
            } else if (ret == OT_FILEMNG_EBUSY) {
                checkDelay = 0;
            } else {
                MLOGE("FILEMNG_SPACEMONITOR_Cover fail:0x%x\n", ret);
            }
#endif
        }
        OT_MUTEX_LOCK(g_context.status.checkMutex);
        OT_MUTEX_LOCK(g_context.status.delayMutex);
        OT_MUTEX_UNLOCK(g_context.mutex);
        g_context.status.waitCheckCondFlag = TD_TRUE;
        /* wait util check space signal */
        OT_COND_WAIT(g_context.status.checkCond, g_context.status.checkMutex);
        g_context.status.waitCheckCondFlag = TD_FALSE;
        OT_MUTEX_UNLOCK(g_context.status.checkMutex);
        /* sleep checkDelay: 1000 * 1000 sec to usec */
        OT_COND_TIMEDWAIT(g_context.status.delayCond, g_context.status.delayMutex, checkDelay * 1000U * 1000U);
        OT_MUTEX_UNLOCK(g_context.status.delayMutex);
    }
    return TD_NULL;
}

td_s32 FILEMNG_SPACEMONITOR_Create(const FILEMNG_SpaceMonitorCfg *cfg)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(cfg, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_context.mutex);
    (td_void)memset_s(&g_context.config, sizeof(g_context.config), 0, sizeof(g_context.config));
    if (cfg->warningStage == 0) {
        OT_MUTEX_UNLOCK(g_context.mutex);
        return TD_SUCCESS;
    }
#ifdef CONFIG_FILEMNG_DTCF
    if (cfg->sharePercent >= 100U) { /* 100: calculate the percentage */
        OT_MUTEX_UNLOCK(g_context.mutex);
        return OT_FILEMNG_EINVAL;
    }
#endif
    if (g_context.status.pid == 0) {
        if (clock_gettime(CLOCK_MONOTONIC, &g_context.status.lastTime) < 0) {
            MLOGE("clock_gettime error:%d \n", errno);
            OT_MUTEX_UNLOCK(g_context.mutex);
            return OT_FILEMNG_EINTER;
        }

        /* init cond */
        OT_COND_INIT(g_context.status.checkCond);
        OT_COND_INIT(g_context.status.delayCond);
        g_context.status.waitCheckCondFlag = TD_FALSE;
        g_context.config = *cfg;
        if (g_context.config.interval == 0) {
            g_context.config.interval = SPACEMONITOR_DEFAULT_INVL;
        }
#ifdef __LITEOS__
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        attr.inheritsched = PTHREAD_EXPLICIT_SCHED;
        attr.schedparam.sched_priority = 11U; /* priority 11 is below default priority(10) */
        td_s32 ret = pthread_create(&g_context.status.pid, &attr, FILEMNG_SPACEMONITOR_SpaceCheckThread, TD_NULL);
        pthread_attr_destroy(&attr);
#else
        td_s32 ret = pthread_create(&g_context.status.pid, TD_NULL, FILEMNG_SPACEMONITOR_SpaceCheckThread, TD_NULL);
#endif
        if (ret != 0) {
            MLOGE("pthread_create error:%d \n", errno);
            OT_COND_DESTROY(g_context.status.delayCond);
            OT_COND_DESTROY(g_context.status.checkCond);
            OT_MUTEX_UNLOCK(g_context.mutex);
            return OT_FILEMNG_EINTER;
        }
    } else {
        MLOGE("SpaceMonitor is running.\n");
    }
    OT_MUTEX_UNLOCK(g_context.mutex);
    return TD_SUCCESS;
}

td_s32 FILEMNG_SPACEMONITOR_Destroy(td_void)
{
    OT_MUTEX_LOCK(g_context.mutex);
    if (g_context.status.pid != 0) {
        g_context.config.interval = 0;
        OT_MUTEX_LOCK(g_context.status.checkMutex);
        if (g_context.status.waitCheckCondFlag != TD_TRUE) {
            MLOGW("SpaceMonitor is busy!!! \n");
            OT_MUTEX_UNLOCK(g_context.status.checkMutex);
            OT_MUTEX_UNLOCK(g_context.mutex);
            return OT_FILEMNG_EBUSY;
        }
        OT_COND_SIGNAL(g_context.status.checkCond);
        OT_COND_DESTROY(g_context.status.checkCond);
        OT_MUTEX_UNLOCK(g_context.status.checkMutex);

        OT_MUTEX_LOCK(g_context.status.delayMutex);
        OT_COND_SIGNAL(g_context.status.delayCond);
        OT_COND_DESTROY(g_context.status.delayCond);
        OT_MUTEX_UNLOCK(g_context.status.delayMutex);

        OT_MUTEX_UNLOCK(g_context.mutex);
        pthread_join(g_context.status.pid, TD_NULL);
        g_context.status.pid = 0;
    } else {
        OT_MUTEX_UNLOCK(g_context.mutex);
    }
    return TD_SUCCESS;
}

td_s32 FILEMNG_SPACEMONITOR_CheckSpace(td_void)
{
    static struct timespec curtime;

    if (clock_gettime(CLOCK_MONOTONIC, &curtime) < 0) {
        MLOGE("clock_gettime error:%d \n", errno);
        return OT_FILEMNG_EINTER;
    }
    if (((g_context.config.interval > 0) &&
        (curtime.tv_sec > (g_context.status.lastTime.tv_sec + (time_t)g_context.config.interval))) ||
        (g_context.status.lastTime.tv_sec == 0)) {
        OT_MUTEX_LOCK(g_context.status.checkMutex);
        OT_COND_SIGNAL(g_context.status.checkCond);
        OT_MUTEX_UNLOCK(g_context.status.checkMutex);
        g_context.status.lastTime = curtime;
    }
    return TD_SUCCESS;
}

td_s32 FILEMNG_SPACEMONITOR_JudgeStage(td_u64 realUsedSize)
{
    eventhub_event_t event;
    eventhub_event_init(&event, OT_EVENT_FILEMNG_BUTT);
    OT_STORAGE_FS_INFO_S fsInfo;
    OT_MUTEX_LOCK(g_context.mutex);
    if (g_context.config.warningStage == 0) {
        OT_MUTEX_UNLOCK(g_context.mutex);
        return TD_SUCCESS;
    }

    td_s32 ret = SS_STORAGEMNG_GetFsInfo(g_context.config.mntPath, &fsInfo);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_context.mutex);
        return OT_FILEMNG_EINTER;
    }
    /* shift right 20 bit, Byte to MB */
    if ((fsInfo.u64AvailableSize >> 20U) <= g_context.config.warningStage) {
        ret = OT_FILEMNG_EFULL;
        event.event_id = EVENTHUB_EV_FILEMNG_SPACE_FULL;
        eventhub_publish(&event);
        MLOGW("space is NOT enough!\n");
    }
    /* shift right 20 bit, Byte to MB */
    if ((fsInfo.u64UsedSize >> 20U) > (realUsedSize + g_context.config.warningStage)) {
        event.event_id = EVENTHUB_EV_FILEMNG_UNIDENTIFICATION;
        ret = OT_FILEMNG_EUNIDENTIFICATION;
        eventhub_publish(&event);
        /* shift right 20 bit, Byte to MB */
        MLOGW("Too many Unrecognized files!used:%llu,realused:%llu,warning:%u\n", (fsInfo.u64UsedSize >> 20U),
            realUsedSize, g_context.config.warningStage);
    }
    OT_MUTEX_UNLOCK(g_context.mutex);
    return ret;
}

