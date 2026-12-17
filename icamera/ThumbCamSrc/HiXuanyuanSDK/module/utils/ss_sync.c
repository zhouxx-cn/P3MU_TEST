/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2026. All rights reserved.
 * Description: common sync functions.
 * Author: Software Develop Team
 * Create: 2018-1-10
 */
#include <unistd.h>
#include <sys/prctl.h>
#include <sys/types.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include "ss_appcomm_util.h"


static pthread_t g_updatePid = 0;
static sem_t g_syncSem;
static pthread_mutex_t g_mutex = PTHREAD_MUTEX_INITIALIZER;

static td_void *AsyncUpdateThread(td_void *argv)
{
    pthread_detach(pthread_self());
    prctl(PR_SET_NAME, __func__, 0, 0, 0);
    do {
        MLOGD("before sync.\n");
        sync();
        MLOGD("after sync finished.\n");
    } while (sem_wait(&g_syncSem) == 0);

    pthread_mutex_lock(&g_mutex);
    sem_destroy(&g_syncSem);
    g_updatePid = 0;
    pthread_mutex_unlock(&g_mutex);
    return TD_NULL;
}

td_s32 SS_Async(td_void)
{
    td_s32 ret = TD_SUCCESS;
    pthread_mutex_lock(&g_mutex);
    if (g_updatePid == 0) {
        if (sem_init(&g_syncSem, 0, 0) != 0) {
            MLOGE("init sem fail:%d\n", errno);
            ret = OT_EINTER;
            goto UNLOCK_EXIT;
        }
        if (pthread_create(&g_updatePid, TD_NULL, AsyncUpdateThread, TD_NULL) != 0) {
            MLOGE("create Update_Thread fail:%d\n", errno);
            sem_destroy(&g_syncSem);
            ret = OT_EINTER;
            goto UNLOCK_EXIT;
        }
    } else {
        if (sem_post(&g_syncSem) != 0) {
            MLOGE("post sem fail:%d\n", errno);
            ret = OT_EINTER;
            goto UNLOCK_EXIT;
        }
    }
    
UNLOCK_EXIT:
    pthread_mutex_unlock(&g_mutex);
    return ret;
}

