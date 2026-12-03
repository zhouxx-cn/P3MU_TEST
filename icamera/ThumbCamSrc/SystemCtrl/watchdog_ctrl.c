#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/msg.h>
#include <unistd.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <fcntl.h>

#include "watchdog_ctrl.h"
#include "common_pub.h"
#include "global_filepath.h"
#include "mysystem.h"
#include "LogManager.h"
#include "global_macro.h"

//1 被监控任务总数为2，有效ID为0-1
#define MAX_WATCH_TASK_ID (2)
#define WATCHDOG_TASK_NAME_LEN (128)

#define WATCHDOG_DEV "/dev/watchdog"

//检测线程轮询周期(秒)，同时作为所有任务存活余量的递减步进
#define WATCHDOG_INTERVAL_NORMAL 5
//看门狗硬件超时时间(秒)，须大于检测周期，保证喂狗周期内不会误复位
#define WATCHDOG_TIMEOUT_SEC 30

//调试标志文件：存在则持续喂狗；关闭看门狗为危险动作，优先使用持续喂狗调试
#define WATCHDOG_DEBUG_FEED_FLAG "/mnt/mtd/.DebugFeedWD"
#define WATCHDOG_DEBUG_CLOSE_FLAG "/mnt/mtd/.DebugCloseWD"

#define WDIOS_DISABLECARD 0x0001 /* Turn off the watchdog timer */
#define WDIOS_ENABLECARD 0x0002  /* Turn on the watchdog timer */

#if defined(__Hi3516CV610__) || defined(__Hi3516CV608__)
#define WATCHDOG_IOCTL_BASE 'W'
#define WDIOC_SETOPTIONS _IOWR(WATCHDOG_IOCTL_BASE, 4, unsigned int)
#define WDIOC_KEEPALIVE _IO(WATCHDOG_IOCTL_BASE, 5)
#define WDIOC_SETTIMEOUT _IOWR(WATCHDOG_IOCTL_BASE, 6, int)
#define WDIOC_GETTIMEOUT _IOR(WATCHDOG_IOCTL_BASE, 7, int)
#endif

/*!
*  \brief 被监控任务信息
*  \note  所有成员受 T_TASKMGR.lock 保护；notify_count 由守护线程按检测周期递减(秒)
*/
typedef struct t_TaskInfo
{
    int watch_en;     /* 监控使能标志：1-监控中 */
    int notify_count; /* 剩余存活余量(秒)，任务通知时重置为time_space */
    int time_space;   /* 最大通知间隔(秒)，超时未通知则触发重启 */
    char task_name[WATCHDOG_TASK_NAME_LEN];
} T_TASKINFO;

/*!
*  \brief 任务监控管理器（task块全局状态）
*/
typedef struct t_TaskMgr
{
    pthread_mutex_t lock;                     /* 保护任务表 */
    unsigned char id_list[MAX_WATCH_TASK_ID]; /* ID占用表：1-已分配 */
    T_TASKINFO task_info[MAX_WATCH_TASK_ID];  /* 任务信息表 */
} T_TASKMGR;

/*!
*  \brief 看门狗设备与守护线程状态（其他块全局状态）
*/
typedef struct t_WatchdogCtrl
{
    pthread_t thread_pid;     /* 守护线程ID */
    int wdg_fd;               /* 看门狗设备句柄：-1-未打开 */
    int mod_inited;           /* 模块初始化标志：1-已初始化 */
    int reboot_flag;          /* 重启标志：置位后停止喂狗，由硬件超时触发复位 */
    volatile int thread_quit; /* 守护线程退出标志 */
} T_WATCHDOG_CTRL;

static T_TASKMGR g_tTaskMgr;
static T_WATCHDOG_CTRL g_tWatchdog = {.wdg_fd = -1};

/*!
*  \brief 读取看门狗硬件超时时间
*  \param piTimeoutSec 输出参数，硬件超时时间(秒)
*  \return 0成功，-1失败
*/
static int watchdog_gettimeout(int *piTimeoutSec)
{
    if ((g_tWatchdog.wdg_fd < 0) || (NULL == piTimeoutSec))
    {
        OPEN_LOG_W("[WatchDog] gettimeout err, fd[%d]\n", g_tWatchdog.wdg_fd);
        return -1;
    }

    if (ioctl(g_tWatchdog.wdg_fd, WDIOC_GETTIMEOUT, piTimeoutSec) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_GETTIMEOUT Error\n");
        return -1;
    }

    return 0;
}

/*!
*  \brief 设置看门狗硬件超时时间
*  \param iTimeoutSec 超时时间(秒)
*  \return 0成功，-1失败
*/
static int watchdog_settimeout(int iTimeoutSec)
{
    if (g_tWatchdog.wdg_fd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return -1;
    }

    if (ioctl(g_tWatchdog.wdg_fd, WDIOC_SETTIMEOUT, &iTimeoutSec) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_SETTIMEOUT Error\n");
        return -1;
    }

    return 0;
}

/*!
*  \brief 喂狗
*  \note  重启流程中（reboot_flag置位或REBOOT_FLAG存在）故意停止喂狗，
*         由硬件看门狗超时触发复位，规避reboot执行后不重启的现象
*  \return 0成功，-1失败（含重启流程中主动停止喂狗）
*/
static int watchdog_feed(void)
{
    if (g_tWatchdog.wdg_fd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return -1;
    }

    if ((g_tWatchdog.reboot_flag) || (access(NEED_REBOOT_FLAG, F_OK) == 0))
    {
        OPEN_LOG_E("[WatchDog] Err!! reboot_flag[%d]\n", g_tWatchdog.reboot_flag);
        return -1;
    }

    if (ioctl(g_tWatchdog.wdg_fd, WDIOC_KEEPALIVE) != 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_KEEPALIVE Error\n");
        return -1;
    }

    return 0;
}

/*!
*  \brief 打开看门狗设备
*  \return 0成功（含已打开），-1失败
*/
static int watchdog_open(void)
{
    int iWdgFd;

    if (g_tWatchdog.wdg_fd >= 0)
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
    g_tWatchdog.wdg_fd = iWdgFd;
    return 0;
}

/*!
*  \brief 关闭看门狗设备（先补喂一次，再失能硬件看门狗后关闭句柄）
*  \return 0成功，-1失败
*/
static int watchdog_close(void)
{
    int iRet;
    int iEnableFlag = WDIOS_DISABLECARD;
    int iFd = g_tWatchdog.wdg_fd;

    if (iFd < 0)
    {
        OPEN_LOG_W("[WatchDog] Close already\n");
        return 0;
    }

    watchdog_feed();

    //失能看门狗
    iRet = ioctl(iFd, WDIOC_SETOPTIONS, &iEnableFlag);
    if (iRet < 0)
    {
        OPEN_LOG_E("[WatchDog] WDIOC_SETOPTIONS Disable Error\n");
        return -1;
    }

    //关闭看门狗设备
    close(iFd);
    g_tWatchdog.wdg_fd = -1;

    OPEN_LOG_I("[WatchDog] Close Finish <Fd=%d>\n", iFd);
    return 0;
}

/*!
*  \brief 守护线程：周期检测各监控任务存活状态并喂狗
*  \note  1、任务notify_count按检测周期递减，扣减到0仍未通知则触发重启；
*         2、任务表访问须持锁，与addtask/removetask/notify互斥；
*         3、退出依赖thread_quit标志，睡眠按1s分段保证退出请求及时响应
*/
static void *thread_do_checkwatch(void *data)
{
    int i;
    int iLoop;

    UNUSED(data);
    PRT_TID_NAME("CheckWatchDog");

    while (0 == g_tWatchdog.thread_quit)
    {
        if (access(WATCHDOG_DEBUG_FEED_FLAG, F_OK) == 0)
        {
            watchdog_feed(); /* 持续喂狗，调试时使用 */
        }
        else if (access(WATCHDOG_DEBUG_CLOSE_FLAG, F_OK) == 0)
        {
            watchdog_close(); /* 危险动作，建议使用上面if的持续喂狗调试办法 */
        }
        else
        {
            pthread_mutex_lock(&g_tTaskMgr.lock);
            for (i = 0; i < MAX_WATCH_TASK_ID; ++i)
            {
                if (g_tTaskMgr.task_info[i].watch_en != 1)
                {
                    continue;
                }
                OPEN_LOG_I("i=%d, TaskName[%s], NotifyCount=[%d]\n", i, g_tTaskMgr.task_info[i].task_name,
                           g_tTaskMgr.task_info[i].notify_count);

                //任务超时未通知，触发重启（RebootLinux内部不返回，持锁调用无影响）
                if (g_tTaskMgr.task_info[i].notify_count <= 0)
                {
                    g_tWatchdog.reboot_flag = 1;
                    OPEN_LOG_E("[WATCH] Task[%d][%s] dead, reboot now\n", i, g_tTaskMgr.task_info[i].task_name);
                    RebootLinux(REBOOT_WATCHDOG);
                }

                //任务存活余量按检测周期递减
                g_tTaskMgr.task_info[i].notify_count -= WATCHDOG_INTERVAL_NORMAL;
            }
            pthread_mutex_unlock(&g_tTaskMgr.lock);

            watchdog_feed();
        }

        //分段睡眠（单次1s，合计一个检测周期），保证退出请求可及时响应
        for (iLoop = 0; (iLoop < WATCHDOG_INTERVAL_NORMAL) && (0 == g_tWatchdog.thread_quit); ++iLoop)
        {
            select_sleep_sec(1);
        }
    }

    return NULL;
}

/*!
*  \brief 添加一个监控任务
*  \param nMaxNotifyTimeSpace 输入参数，通知消息最大时间间隔(秒)，超时未通知将触发重启
*  \param pnTaskID 输出参数，分配的任务ID
*  \param szTaskName 任务名字，以供后面输出提供给使用者看
*  \return 0成功，负值失败：-1未初始化 -2参数非法 -3句柄为空 -4任务名为空 -5任务表已满
*  \note  任务总数上限MAX_WATCH_TASK_ID；须在watchdog_init成功后调用
*/
int watchdog_addtask(int nMaxNotifyTimeSpace, int *pnTaskID, char *szTaskName)
{
    int i;

    if (1 != g_tWatchdog.mod_inited)
    {
        OPEN_LOG_E("[WATCH] watchdog_addtask() err, watchdog not inited\n");
        return -1;
    }

    if (0 >= nMaxNotifyTimeSpace)
    {
        OPEN_LOG_E("[WATCH] watchdog_addtask() err, nMaxNotifyTimeSpace = %d\n", nMaxNotifyTimeSpace);
        return -2;
    }

    if (NULL == pnTaskID)
    {
        OPEN_LOG_E("[WATCH] watchdog_addtask() err, pnTaskID is NULL\n");
        return -3;
    }

    if ((NULL == szTaskName) || ('\0' == szTaskName[0]))
    {
        OPEN_LOG_E("[WATCH] watchdog_addtask() err, szTaskName invalid\n");
        return -4;
    }

    pthread_mutex_lock(&g_tTaskMgr.lock);

    for (i = 0; i < MAX_WATCH_TASK_ID; ++i)
    {
        if (0 == g_tTaskMgr.id_list[i])
        {
            break;
        }
    }

    if (i >= MAX_WATCH_TASK_ID)
    {
        OPEN_LOG_E("[WATCH] watchdog_addtask() err, Task full, MaxID = %d\n", MAX_WATCH_TASK_ID);
        pthread_mutex_unlock(&g_tTaskMgr.lock);
        return -5;
    }

    g_tTaskMgr.task_info[i].watch_en = 1;
    g_tTaskMgr.task_info[i].time_space = nMaxNotifyTimeSpace;
    g_tTaskMgr.task_info[i].notify_count = nMaxNotifyTimeSpace;
    strncpy(g_tTaskMgr.task_info[i].task_name, szTaskName, WATCHDOG_TASK_NAME_LEN - 1);
    g_tTaskMgr.task_info[i].task_name[WATCHDOG_TASK_NAME_LEN - 1] = '\0';

    *pnTaskID = i;
    g_tTaskMgr.id_list[i] = 1;

    OPEN_LOG_I("[WATCH] watchdog_addtask ok, TaskID[%d], TaskName[%s]\n", i, g_tTaskMgr.task_info[i].task_name);
    pthread_mutex_unlock(&g_tTaskMgr.lock);

    return 0;
}

/*!
*  \brief 删除一个监控任务
*  \param nTaskID 被监控任务的ID，该ID为任务添加时，由守护自动分配
*  \return 0成功，负值失败：-1未初始化 -2ID越界 -3ID未分配
*/
int watchdog_removetask(int nTaskID)
{
    char szTaskName[WATCHDOG_TASK_NAME_LEN] = {0};

    if (1 != g_tWatchdog.mod_inited)
    {
        OPEN_LOG_E("[WATCH] watchdog_removetask() err, watchdog not inited\n");
        return -1;
    }

    if ((nTaskID < 0) || (nTaskID >= MAX_WATCH_TASK_ID))
    {
        OPEN_LOG_E("[WATCH] watchdog_removetask() err, nMaxTaskID = %d, nTaskID = %d\n", MAX_WATCH_TASK_ID, nTaskID);
        return -2;
    }

    pthread_mutex_lock(&g_tTaskMgr.lock);

    if (0 == g_tTaskMgr.id_list[nTaskID])
    {
        pthread_mutex_unlock(&g_tTaskMgr.lock);
        OPEN_LOG_E("[WATCH] watchdog_removetask() err, invalid nTaskID = %d\n", nTaskID);
        return -3;
    }

    //先保存任务名再清理，避免日志打印到已清空的数据
    strncpy(szTaskName, g_tTaskMgr.task_info[nTaskID].task_name, WATCHDOG_TASK_NAME_LEN - 1);

    memset(&g_tTaskMgr.task_info[nTaskID], 0, sizeof(T_TASKINFO));
    g_tTaskMgr.id_list[nTaskID] = 0;

    pthread_mutex_unlock(&g_tTaskMgr.lock);

    OPEN_LOG_I("[WATCH] watchdog_removetask ok, TaskID[%d], TaskName[%s]\n", nTaskID, szTaskName);
    return 0;
}

/*!
*  \brief 由被监控任务调用，通知守护线程，被监控任务还在正常运行
*  \param nTaskID 被监控任务的ID，该ID为任务添加时，由守护线程自动分配
*  \return 0成功，负值失败：-1未初始化 -2ID越界 -3ID未分配
*/
int watchdog_notify_tasklive(int nTaskID)
{
    if (1 != g_tWatchdog.mod_inited)
    {
        OPEN_LOG_E("[WATCH] watchdog_notify_tasklive() err, watchdog not inited\n");
        return -1;
    }

    if ((nTaskID < 0) || (nTaskID >= MAX_WATCH_TASK_ID))
    {
        OPEN_LOG_E("[WATCH] watchdog_notify_tasklive() err, nMaxTaskID = %d, nTaskID = %d\n", MAX_WATCH_TASK_ID,
                   nTaskID);
        return -2;
    }

    pthread_mutex_lock(&g_tTaskMgr.lock);
    if (0 == g_tTaskMgr.id_list[nTaskID])
    {
        pthread_mutex_unlock(&g_tTaskMgr.lock);
        return -3;
    }

    //重置存活余量
    g_tTaskMgr.task_info[nTaskID].notify_count = g_tTaskMgr.task_info[nTaskID].time_space;

    pthread_mutex_unlock(&g_tTaskMgr.lock);
    return 0;
}

/*!
*  \brief 初始化看门狗守护：初始化任务表、打开设备、设置硬件超时、启动检测线程
*  \return 0成功，-1失败（失败时已回滚已占用资源）
*/
int watchdog_init(void)
{
    int iTimeoutSec = WATCHDOG_TIMEOUT_SEC;

    if (0 != g_tWatchdog.mod_inited)
    {
        return 0;
    }

    /* 1、初始化任务管理器 */
    memset(&g_tTaskMgr, 0, sizeof(T_TASKMGR));
    pthread_mutex_init(&g_tTaskMgr.lock, NULL);

    /* 2、开启WatchDog并设置硬件超时 */
    if (0 != watchdog_open())
    {
        pthread_mutex_destroy(&g_tTaskMgr.lock);
        return -1;
    }

    if (0 != watchdog_settimeout(iTimeoutSec))
    {
        watchdog_close();
        pthread_mutex_destroy(&g_tTaskMgr.lock);
        return -1;
    }

    watchdog_gettimeout(&iTimeoutSec);
    OPEN_LOG_I("WATCH_Init iTimeoutSec[%d]\n", iTimeoutSec);

    /* 3、创建检测线程 */
    if (pthread_create(&g_tWatchdog.thread_pid, NULL, thread_do_checkwatch, NULL) != 0)
    {
        OPEN_LOG_E("[WATCH] Fail to create thread_do_checkwatch thread!\n");
        watchdog_close();
        pthread_mutex_destroy(&g_tTaskMgr.lock);
        return -1;
    }

    g_tWatchdog.mod_inited = 1;
    return 0;
}

/*!
*  \brief 退出看门狗守护：停止检测线程、清理任务表、关闭设备、销毁锁
*  \return 0成功
*  \note  1、退出过程最长耗时约一个检测周期（等待守护线程退出）；
*         2、重启流程中（reboot_flag置位或REBOOT_FLAG存在）保持看门狗开启且
*            不再喂狗，由硬件超时触发复位，此时不关闭设备
*/
int watchdog_uninit(void)
{
    int i;

    if (0 == g_tWatchdog.mod_inited)
    {
        return 0;
    }

    /* 1、先复位初始化标志，拒绝新的API请求 */
    g_tWatchdog.mod_inited = 0;

    /* 2、停止守护线程：置退出标志并等待线程结束（最长约一个检测周期） */
    g_tWatchdog.thread_quit = 1;
    pthread_join(g_tWatchdog.thread_pid, NULL);
    g_tWatchdog.thread_quit = 0; /* 复位退出标志，便于后续重新init */

    /* 3、清理所有监控任务 */
    pthread_mutex_lock(&g_tTaskMgr.lock);
    for (i = 0; i < MAX_WATCH_TASK_ID; i++)
    {
        if (0 != g_tTaskMgr.id_list[i])
        {
            OPEN_LOG_I("[WATCH] uninit remove TaskID[%d], TaskName[%s]\n", i, g_tTaskMgr.task_info[i].task_name);
        }
        memset(&g_tTaskMgr.task_info[i], 0, sizeof(T_TASKINFO));
        g_tTaskMgr.id_list[i] = 0;
    }
    pthread_mutex_unlock(&g_tTaskMgr.lock);

    /* 4、关闭看门狗设备：重启流程中不关闭，保持断喂触发硬件复位 */
    if ((0 == g_tWatchdog.reboot_flag) && (access(NEED_REBOOT_FLAG, F_OK) != 0))
    {
        watchdog_close();
    }
    else
    {
        OPEN_LOG_W("[WatchDog] reboot pending, keep watchdog running\n");
    }

    /* 5、销毁互斥锁并复位模块状态 */
    pthread_mutex_destroy(&g_tTaskMgr.lock);
    g_tWatchdog.reboot_flag = 0;

    OPEN_LOG_I("[WATCH] watchdog_uninit ok\n");
    return 0;
}
