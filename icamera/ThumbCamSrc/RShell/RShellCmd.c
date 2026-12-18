/*
    * ShellCmd.c
    *
    *  Created on: Dec 1, 2020
    *      Author: ad
    */

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/ioctl.h>

#include <netinet/in.h>
#include <pthread.h>

#include "RShellCmd.h"
#include "CQAdapter.h"
#include "mysystem.h"
#include "LogManager.h"
#include "global_macro.h"
#include "net_api.h"
#include "thumcam_hsm.h"
#include "storage_ctrl.h"
#include "filemng_ctrl.h"
#include "rec_ctrl.h"
#include "param_apply.h" /* param_get/param_set/param_list：同一门面（§5.8）；CFG_ID_* */

/**
 * @brief  RShell 调试命令：recstart —— 启动一段录像任务（阶段 2 链路验证入口）
 * @note   生产路径由 HSM REC 状态驱动（阶段 4 接入），本命令仅调试用
 */
static void shell_cmd_recstart(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    (void)rec_task_start();
}

/**
 * @brief  RShell 调试命令：recstop —— 停止当前录像任务（同步封口落盘）
 */
static void shell_cmd_recstop(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    (void)rec_task_stop();
}

/**
 * @brief  RShell 调试命令：filemng_ls —— 列出 DTCF 索引内的录像/照片文件
 */
static void shell_cmd_filemng_ls(int argc, char *argv[])
{
    int maxLines = (argc >= 1) ? atoi(argv[0]) : 0;
    filemng_ctrl_list_files(maxLines);
}

/**
 * @brief  RShell 调试命令：filemng_repair —— 手动触发一次断电修复
 */
static void shell_cmd_filemng_repair(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    (void)filemng_ctrl_repair_now();
}

typedef void (*SHELL_CMD_FUNC)(int argc, char *argv[]);

typedef struct tagShellCmdTblInfo
{
    const char *cmd;
    SHELL_CMD_FUNC pShellCmdFunc;
} ShellCmdTblInfo;

void shell_set_log_enable(int argc, char *argv[])
{
    if (argc < 1)
    {
        OPEN_LOG_W("Usage:\n");
        OPEN_LOG_W("log_enable 1 => open printf log!!! redirect to /dev/ttyAMA0\n");
        OPEN_LOG_W("log_enable 0 => close printf log!!! redirect to /dev/null\n");
        return;
    }

    OPEN_LOG_W("%s => set log enable: %d\n", __FUNCTION__, atoi(argv[0]));
    SetLogEnable(atoi(argv[0]));
}

void shell_set_log_level(int argc, char *argv[])
{
    if (argc < 1)
    {
        /* 打印当前的日志级别 */
        OPEN_LOG_E("cur log level:%d\n", get_log_level());
        OPEN_LOG_E("Usage: log_level level(0~5) \n");
        return;
    }

    int level = atoi(argv[0]);

    if ((level < DEBUG_LOG_LEVEL_NONE) || (level > DEBUG_LOG_LEVEL_ALL))
    {
        OPEN_LOG_E("Usage: log_level level(0~5) \n");
        return;
    }

    OPEN_LOG_I("set log level is from %d to:%d \n", get_log_level(), level);
    set_log_level(level);
}

void shell_set_log_module(int argc, char *argv[])
{
    if (argc < 2)
    {
        /* 打印当前的日志级别 */
        OPEN_LOG_E("***************************************************\n");
        OPEN_LOG_E("examle:                                            \n");
        OPEN_LOG_E("	 log_module module(0~31,>=256) enable(0~1)	   \n");
        OPEN_LOG_E("     log_module 1  1                               \n");
        OPEN_LOG_E("module state: > 256 ALL                            \n");

        int i = 0;
        for (i = 0; i < 32; i++)
        {
            char *name = GetLogModuleName((LOG_MODULE_E)(0x0001 << i));
            if (name)
            {
                OPEN_LOG_W("  %-2d    %-10s   [%d] \n", i, name, GetLogModuleEnable((LOG_MODULE_E)(0x0001 << i)));
            }
        }

        return;
    }

    LOG_MODULE_E moduleBit = LOG_MODULE_OPEN;
    unsigned int index = (unsigned int)atoi(argv[0]);
    unsigned int enable = (unsigned int)atoi(argv[1]);

    if (index >= 0 && index < 32)
    {
        moduleBit = (LOG_MODULE_E)(0x0001 << index);
    }
    else
    {
        if (index < 256)
        {
            OPEN_LOG_E("***************************************************\n");
            OPEN_LOG_E("examle: 										   \n");
            OPEN_LOG_E("	 log_module module(0~31,>=256) enable(0~1)	   \n");
            OPEN_LOG_E("	 log_module 1  1							   \n");
            return;
        }

        moduleBit = LOG_MODULE_ALL;
    }

    OPEN_LOG_I("***************************************************\n");
    OPEN_LOG_I("Set log module, module=[%d] enable=[%d] moduleBit=[0x%08X]\n", index, enable, (unsigned int)moduleBit);
    SetLogModuleEnable(moduleBit, enable);

    OPEN_LOG_I("module state: \n");
    int i = 0;
    for (i = 0; i < 32; i++)
    {
        char *name = GetLogModuleName((LOG_MODULE_E)(0x0001 << i));
        if (name)
        {
            OPEN_LOG_W("  %-2d    %-10s   [%d] \n", i, name, GetLogModuleEnable((LOG_MODULE_E)(0x0001 << i)));
        }
    }
}

void shell_cmd_circle_info(int argc, char *argv[])
{
    CQ_ADAPTER_STATUS_S stStatus;
    if (CQ_ADAPTER_OK == CQAdapter_GetStatus(&stStatus))
    {
        OPEN_LOG_W("circle info: %d, %d, %d, %d, %d\n", stStatus.s32UsedSpace, stStatus.s32TotalSpace,
                   stStatus.s32NodeCount, stStatus.s32BufferedMs, stStatus.s32HasIdr);
    }
}

void shell_cmd_netinfo(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    net_debug_dump(); /* 网络调试信息经日志输出 */
}

void shell_cmd_apswitch(int argc, char *argv[])
{
    if (argc < 1)
    {
        /* 打印当前的日志级别 */
        OPEN_LOG_E("cur ap switch:%d\n", net_get_ap_switch());
        OPEN_LOG_E("Usage: apswitch switch(0~1) \n");
        return;
    }

    int switch_val = atoi(argv[0]);
    if ((switch_val < 0) || (switch_val > 1))
    {
        OPEN_LOG_E("Usage: apswitch switch(0~1) \n");
        return;
    }

    net_set_ap_switch(switch_val);
    OPEN_LOG_I("shell_cmd_apswitch to %d\n", switch_val);
}

void shell_cmd_blswitch(int argc, char *argv[])
{
    if (argc < 1)
    {
        /* 打印当前的日志级别 */
        OPEN_LOG_E("cur bl switch:%d\n", net_bt_is_open());
        OPEN_LOG_E("Usage: blswitch switch(0~1) \n");
        return;
    }

    int switch_val = atoi(argv[0]);
    if (switch_val)
    {
        net_bt_start(NET_BT_MODE_GENERAL);
    }
    else
    {
        net_bt_stop();
    }

    OPEN_LOG_I("shell_cmd_blswitch to %d\n", switch_val);
}

void shell_cmd_hsminfo(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    ThumCam_HSM_DumpInfo(NULL);
}

/**
 * @brief  RShell 调试命令：param_get <id> —— 读当前配置值（经 param_apply 门面）
 */
static void shell_cmd_param_get(int argc, char *argv[])
{
    int id = (argc >= 1) ? atoi(argv[0]) : -1;
    param_value_t v;

    if (id < 0 || id >= CFG_ID_MAX || param_apply_get(id, &v) != 0)
    {
        OPEN_LOG_E("param_get: bad id %d (0..%d)\n", id, CFG_ID_MAX - 1);
        return;
    }
    OPEN_LOG_I("cfg[%d] = %d\n", id, v.v.i);
}

/**
 * @brief  RShell 调试命令：param_set <id> <val> —— 写参数（与 UI 同一全流程：
 *         校验/同值过滤/生效/回滚/落盘；录像中 C 类拒绝在此直接可见）。
 *         仅调试用：生效函数在 RShell 线程执行，勿与 UI 设置并发压测
 */
static void shell_cmd_param_set(int argc, char *argv[])
{
    int id, val, rc;
    param_value_t v;

    if (argc < 2)
    {
        OPEN_LOG_E("usage: param_set <id 0..%d> <val>\n", CFG_ID_MAX - 1);
        return;
    }
    id = atoi(argv[0]);
    val = atoi(argv[1]);
    v.type = PARAM_VALUE_INT;
    v.v.i = val;
    rc = param_apply_set(id, &v);
    if (rc < 0)
    {
        OPEN_LOG_E("param_set cfg[%d]=%d rejected: %d\n", id, val, rc);
        return;
    }
    OPEN_LOG_I("param_set cfg[%d]=%d ok, eff=%s\n", id, val, (rc == PA_PENDING) ? "pending-recstart" : "acted");
}

/**
 * @brief  RShell 调试命令：param_list —— 打印分发表全部当前值（权威源 Param）
 */
static void shell_cmd_param_list(int argc, char *argv[])
{
    int i;

    (void)argc;
    (void)argv;
    for (i = 0; i < CFG_ID_MAX; i++)
    {
        param_value_t v;
        if (param_apply_get(i, &v) == 0)
        {
            OPEN_LOG_I("cfg[%2d] = %d\n", i, v.v.i);
        }
    }
}

const ShellCmdTblInfo sShellCmdTbl[] = {{"log_enable", shell_set_log_enable},
                                        {"log_level", shell_set_log_level},
                                        {"log_module", shell_set_log_module},
                                        {"circleinfo", shell_cmd_circle_info},
                                        {"netinfo", shell_cmd_netinfo},
                                        {"apswitch", shell_cmd_apswitch},
                                        {"blswitch", shell_cmd_blswitch},
                                        {"hsminfo", shell_cmd_hsminfo},
                                        {"sdformat", shell_cmd_sdformat},
                                        {"recstart", shell_cmd_recstart},
                                        {"recstop", shell_cmd_recstop},
                                        {"filemng_ls", shell_cmd_filemng_ls},
                                        {"filemng_repair", shell_cmd_filemng_repair},
                                        {"param_get", shell_cmd_param_get},
                                        {"param_set", shell_cmd_param_set},
                                        {"param_list", shell_cmd_param_list}};

void createShellCmdSymLink(void)
{
    if (0 != access("/tmp/usr/bin", 0))
    {
        mysystem("mkdir -p /tmp/usr/bin");
    }

    unsigned int loop = 0;
    for (loop = 0; loop < sizeof(sShellCmdTbl) / sizeof(sShellCmdTbl[0]); loop++)
    {
        char softlink[128] = {0};
        snprintf(softlink, 128, "/tmp/usr/bin/%s", sShellCmdTbl[loop].cmd);
        symlink("/mnt/app/bin/RShell", softlink);
    }
}

void execShellCmd(const char *shell, int argc, char *argv[])
{
    unsigned int loop = 0;
    for (loop = 0; loop < sizeof(sShellCmdTbl) / sizeof(sShellCmdTbl[0]); loop++)
    {
        if (!strcmp(sShellCmdTbl[loop].cmd, shell))
        {
            sShellCmdTbl[loop].pShellCmdFunc(argc, argv);
            break;
        }
    }
}

int StartShellCmdLoop(void)
{
    /* 创建Shell命令软链接 */
    createShellCmdSymLink();

    /* 主循环，处理Shell命令 */
    int shellSockFd = -1;
    struct sockaddr_in shellClientaddr;
    socklen_t addrlen = sizeof(shellClientaddr);

    shellSockFd = socket(AF_INET, SOCK_DGRAM, 0);
    if (shellSockFd == -1)
    {
        OPEN_LOG_E("Create socket fail, error:%s\n", strerror(errno));
        return -1;
    }

    int reuse = 1;
    setsockopt(shellSockFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    char shellCmdBuf[1024];
    ssize_t recvbytes = 0;
    struct sockaddr_in shellServaddr;
    shellServaddr.sin_family = AF_INET;
    shellServaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    shellServaddr.sin_port = htons(8822);

    if (bind(shellSockFd, (const struct sockaddr *)&shellServaddr, sizeof(shellServaddr)) == -1)
    {
        OPEN_LOG_E("Bind shell socket fail, error:%s\n", strerror(errno));
        close(shellSockFd);
        return -1;
    }

    while (1)
    {
        memset(shellCmdBuf, 0x00, sizeof(shellCmdBuf));
        memset(&shellClientaddr, 0, sizeof(struct sockaddr_in));

        recvbytes =
            recvfrom(shellSockFd, shellCmdBuf, sizeof(shellCmdBuf), 0, (struct sockaddr *)&shellClientaddr, &addrlen);
        if (recvbytes < 0)
        {
            if (errno == EINTR)
            {
                usleep(10);
                continue;
            }
            else
            {
                OPEN_LOG_E("recvfrom shell socket failed\n");
                break;
            }
        }

        OPEN_LOG_I("Recv RShell : [%s]\n", shellCmdBuf);

        /* 解析Shell命令 */
        int shellArgc = 0;
        char *shellArgv[32]; /* 最多支持32个参数 */
        char delim[] = " ";
        char *token;
        for (token = strtok(shellCmdBuf, delim); token != NULL; token = strtok(NULL, delim))
        {
            shellArgv[shellArgc++] = token;
            if (shellArgc >= 31)
            {
                OPEN_LOG_W("Too many shell args\n");
                break;
            }
        }

        if (shellArgc >= 1)
        {
            /* 执行Shell命令 */
            execShellCmd(shellArgv[0], (shellArgc - 1), (shellArgv + 1));
        }
    }

    close(shellSockFd);

    return 0;
}

void *RshellCmdBody(void *arg)
{
    UNUSED(arg);
    PRT_TID_NAME("RshellCmdBody");
    pthread_detach(pthread_self());

    StartShellCmdLoop();
    return NULL;
}

int RShellCmdInit(void)
{
    /*
        #ifndef __USE_RSHELL__
        OPEN_LOG_W("is not support Rshell!!!\n");
        return 0;
        #endif
    */
    pthread_t Rshell_tid;
    if (pthread_create(&Rshell_tid, NULL, RshellCmdBody, NULL) != 0)
    {
        OPEN_LOG_W("Failed to create RshellCmdBody thread\n");
        return -1;
    }

    return 0;
}
