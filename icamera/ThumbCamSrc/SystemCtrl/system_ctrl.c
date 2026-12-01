#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/msg.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <fcntl.h>

#include "system_ctrl.h"
#include "common_pub.h"
#include "mysystem.h"
#include "LogManager.h"
#include "global_macro.h"

//1 被监控任务总数为2，有效ID为0-1
#define MAX_WATCH_TASK_ID (2)

typedef struct t_TaskInfo
{
    int WatchEn;
    int NotifyCount;
    char TaskName[128];
} T_TASKINFO;

typedef struct t_TaskMgr
{
    pthread_mutex_t m_lock;
    unsigned char m_nIDList[MAX_WATCH_TASK_ID];
} T_TASKMGR;

#define REBOOT_FLAG "/tmp/RebootFlag"
#define WATCHDOG_DEV "/dev/watchdog"
#define WATCHDOG_INTERVAL_NORMAL 5

#define WDIOS_DISABLECARD 0x0001 /* Turn off the watchdog timer */
#define WDIOS_ENABLECARD 0x0002  /* Turn on the watchdog timer */

#if defined(__Hi3516CV610__) || defined(__Hi3516CV608__)
#define WATCHDOG_IOCTL_BASE 'W'
#define WDIOC_SETOPTIONS _IOWR(WATCHDOG_IOCTL_BASE, 4, unsigned int)
#define WDIOC_KEEPALIVE _IO(WATCHDOG_IOCTL_BASE, 5)
#define WDIOC_SETTIMEOUT _IOWR(WATCHDOG_IOCTL_BASE, 6, int)
#define WDIOC_GETTIMEOUT _IOR(WATCHDOG_IOCTL_BASE, 7, int)
#endif

static int g_iWdgFd = -1; //看门狗文件句柄
static int g_bWatchModInited = 0;
static T_TASKMGR g_tTaskMgr;
static T_TASKINFO g_task_info[MAX_WATCH_TASK_ID];
static int g_nTimeSpace[MAX_WATCH_TASK_ID];
static int g_RebootFlag = 0;

static int WatchDogOp_GetTimeout(int *iTimeoutSec)
{
    if (g_iWdgFd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return -1;
    }

    if (ioctl(g_iWdgFd, WDIOC_GETTIMEOUT, &iTimeoutSec) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_GETTIMEOUT Error\n");
        return -1;
    }

    return 0;
}

static int WatchDogOp_SetTimeout(int iTimeoutSec)
{
    if (g_iWdgFd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return -1;
    }

    if (ioctl(g_iWdgFd, WDIOC_SETTIMEOUT, &iTimeoutSec) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_SETTIMEOUT Error\n");
        return -1;
    }

    return 0;
}

static int WatchDogOp_Feed(void)
{
    if (g_iWdgFd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return -1;
    }

    //有时会出现reboot执行后不重启的现象，所以增加此标志来停止喂狗
    if ((g_RebootFlag) || (access(REBOOT_FLAG, F_OK) == 0))
    {
        OPEN_LOG_E("[WatchDog] Err!! g_RebootFlag[%d]\n", g_RebootFlag);
        return -1;
    }

    if (ioctl(g_iWdgFd, WDIOC_KEEPALIVE) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_KEEPALIVE Error\n");
        return -1;
    }

    return 0;
}

static int WatchDogOp_Open(void)
{
    int iWdgFd;

    if (g_iWdgFd > 0)
    {
        OPEN_LOG_W("[WatchDog] Has Been Opend...\n");
        return 0;
    }

    //打开看门狗设备
    iWdgFd = open(WATCHDOG_DEV, O_RDWR, 0);
    if (iWdgFd < 0)
    {
        OPEN_LOG_E("[WatchDog] Open Error\n");
        return -1;
    }

    OPEN_LOG_I("[WatchDog] Open Success <Fd=%d>\n", iWdgFd);
    g_iWdgFd = iWdgFd;
    return 0;
}

static int WatchDogOp_Close(void)
{
    int iRet = -1;
    int iEnableFlag = WDIOS_DISABLECARD;

    if (g_iWdgFd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return 0;
    }

    WatchDogOp_Feed();

    //关使能看门狗
    iRet = ioctl(g_iWdgFd, WDIOC_SETOPTIONS, &iEnableFlag);
    if (iRet < 0)
    {
        return -1;
    }

    //关闭看门狗设备
    close(g_iWdgFd);
    g_iWdgFd = -1;

    OPEN_LOG_I("[WatchDog] Close Finish <Fd=%d>\n", g_iWdgFd);
    return 0;
}

static void *thread_do_checkwatch(void *data)
{
    UNUSED(data);

    PRT_TID_NAME("CheckWatchDog");
    pthread_detach(pthread_self());

    int i;

    while (1)
    {
        if (access("/mnt/mtd/.DebugFeedWD", F_OK) == 0)
        {
            /* 持续喂狗，调试时使用 */
            WatchDogOp_Feed();
        }
        else if (access("/mnt/mtd/.DebugCloseWD", F_OK) == 0)
        {
            /* 危险动作，建议使用上面if的持续喂狗调试办法 */
            WatchDogOp_Close();
        }
        else
        {
            for (i = 0; i < MAX_WATCH_TASK_ID; ++i)
            {
                if (g_task_info[i].WatchEn != 1)
                {
                    continue;
                }
                OPEN_LOG_I("i=%d, TaskName[%s], NotifyCount=[%d]\n", i, g_task_info[i].TaskName,
                           g_task_info[i].NotifyCount);

                //任务异常，重启
                if (g_task_info[i].NotifyCount < 0)
                {
                    g_RebootFlag = 1;
                    RebootLinux(REBOOT_WATCHDOG);
                }

                //任务计数
                g_task_info[i].NotifyCount -= WATCHDOG_INTERVAL_NORMAL;
            }

            WatchDogOp_Feed();
        }
        sleep(WATCHDOG_INTERVAL_NORMAL);
    }

    return NULL;
}

int WATCH_AddTask(int nMaxNotifyTimeSpace, int *pnTaskID, char *szTaskName)
{
    int i;

    if (1 != g_bWatchModInited)
    {
        OPEN_LOG_E("[WATCH] WATCH_AddTask() err, InitWatch() failed\n");
        return -1;
    }

    if (0 >= nMaxNotifyTimeSpace)
    {
        OPEN_LOG_E("[WATCH] WATCH_AddTask() err, nMaxNotifyTimeSpace = %d\n", nMaxNotifyTimeSpace);
        return -2;
    }

    if (NULL == pnTaskID)
    {
        OPEN_LOG_E("[WATCH] WATCH_AddTask() err, pnTaskID = %d\n", (int)pnTaskID);
        return -3;
    }

    if (0 == strcmp(szTaskName, ""))
    {
        OPEN_LOG_E("[WATCH] WATCH_AddTask() err, szTaskName is NULL\n");
        return -4;
    }

    pthread_mutex_lock(&g_tTaskMgr.m_lock);

    for (i = 0; i < MAX_WATCH_TASK_ID; ++i)
    {
        if (0 == g_tTaskMgr.m_nIDList[i])
        {
            break;
        }
    }

    if (i >= MAX_WATCH_TASK_ID)
    {
        OPEN_LOG_E("[WATCH] WATCH_AddTask() err, Task full, MaxID = %d\n", MAX_WATCH_TASK_ID);
        pthread_mutex_unlock(&g_tTaskMgr.m_lock);
        return -4;
    }

    g_nTimeSpace[i] = nMaxNotifyTimeSpace;

    g_task_info[i].WatchEn = 1;
    g_task_info[i].NotifyCount = g_nTimeSpace[i];
    strncpy(g_task_info[i].TaskName, szTaskName, sizeof(g_task_info[i].TaskName));

    *pnTaskID = i;
    g_tTaskMgr.m_nIDList[i] = 1;
    pthread_mutex_unlock(&g_tTaskMgr.m_lock);

    OPEN_LOG_I("[WATCH] WATCH_AddTask ok, TaskID[%d], TaskName[%s]\n", i, g_task_info[i].TaskName);
    return 0;
}

int WATCH_RemoveTask(int nTaskID)
{
    int i = 0;

    if (1 != g_bWatchModInited)
    {
        OPEN_LOG_E("[WATCH] WATCH_RemoveTask() err, InitWatch() failed\n");
        return -1;
    }

    if ((nTaskID < 0) || (nTaskID >= MAX_WATCH_TASK_ID))
    {
        OPEN_LOG_E("[WATCH] WATCH_RemoveTask() err, nMaxTaskID = %d, nTaskID = %d\n", MAX_WATCH_TASK_ID, nTaskID);
        return -2;
    }

    pthread_mutex_lock(&g_tTaskMgr.m_lock);

    if (0 == g_tTaskMgr.m_nIDList[nTaskID])
    {
        pthread_mutex_unlock(&g_tTaskMgr.m_lock);
        OPEN_LOG_E("[WATCH] WATCH_RemoveTask() err, invalid nTaskID = %d\n", nTaskID);
        return -3;
    }

    g_nTimeSpace[nTaskID] = 0;
    memset(&(g_task_info[nTaskID]), 0, sizeof(T_TASKINFO));
    g_tTaskMgr.m_nIDList[nTaskID] = 0;

    pthread_mutex_unlock(&g_tTaskMgr.m_lock);
    OPEN_LOG_I("[WATCH] WATCH_RemoveTask ok, TaskID[%d], TaskName[%s]\n", nTaskID, g_task_info[nTaskID].TaskName);
    return 0;
}

int WATCH_NotifyTaskLive(int nTaskID)
{
    if (1 != g_bWatchModInited)
    {
        OPEN_LOG_E("[WATCH] WATCH_NotifyTaskLive() err, InitWatch() failed\n");
        return -1;
    }

    if ((nTaskID < 0) || (nTaskID >= MAX_WATCH_TASK_ID))
    {
        OPEN_LOG_E("[WATCH] WATCH_NotifyTaskLive() err, nMaxTaskID = %d, nTaskID = %d\n", MAX_WATCH_TASK_ID, nTaskID);
        return -2;
    }

    pthread_mutex_lock(&g_tTaskMgr.m_lock);
    if (0 == g_tTaskMgr.m_nIDList[nTaskID])
    {
        pthread_mutex_unlock(&g_tTaskMgr.m_lock);
        return -3;
    }
    g_task_info[nTaskID].NotifyCount = g_nTimeSpace[nTaskID];

    pthread_mutex_unlock(&g_tTaskMgr.m_lock);
    return 0;
}

int init_watchdog(void)
{
    if (0 != g_bWatchModInited)
    {
        return 0;
    }

    /* 1、初始化变量 */
    memset(&g_tTaskMgr, 0, sizeof(T_TASKMGR));
    for (int i = 0; i < MAX_WATCH_TASK_ID; i++)
    {
        g_nTimeSpace[i] = 0;
        memset(&g_task_info[i], 0, sizeof(T_TASKINFO));
    }
    pthread_mutex_init(&g_tTaskMgr.m_lock, NULL);

    /* 2、开启WatchDog */
    int iTimeoutSec = 30;
    WatchDogOp_Open();
    WatchDogOp_SetTimeout(iTimeoutSec);
    WatchDogOp_GetTimeout(&iTimeoutSec);
    OPEN_LOG_I("WATCH_Init iTimeoutSec[%d]\n", iTimeoutSec);

    /* 3、创建检测线程 */
    pthread_t pid;
    if (pthread_create(&pid, NULL, thread_do_checkwatch, NULL))
    {
        OPEN_LOG_E("[WATCH] Fail to create thread_do_checkwatch thread!\n");
        return -1;
    }

    g_bWatchModInited = 1;
    return 0;
}
