#include <semaphore.h>
#include <sys/signal.h>
#include <unistd.h>

#include "RShellCmd.h"
#include "mysystem.h"
#include "thumbcam_demo.h"

#include "CQAdapter.h"
#include "xrs_sdk.h"
#include "system_ctrl.h"

/* MAIN模块日志接口 */
#define MAIN_LOG_E(format...) LOG_E(LOG_MODULE_MAIN, format)
#define MAIN_LOG_W(format...) LOG_W(LOG_MODULE_MAIN, format)
#define MAIN_LOG_I(format...) LOG_I(LOG_MODULE_MAIN, format)
#define MAIN_LOG_D(format...) LOG_D(LOG_MODULE_MAIN, format)

static void sigstop(int signo)
{
    int n = 0;
    char buf[128];

    if (signo == SIGSEGV)
    {
        n = snprintf(buf, sizeof(buf), "[Error] Segmentation fault detected! Signal:%d\n", signo);
    }
    else
    {
        n = snprintf(buf, sizeof(buf), "[Error] Signal %d caught, aborting.\n", signo);
    }
    (void)write(STDERR_FILENO, buf, n); // write() 是异步信号安全的

    _exit(1);
}

static void init_signal_handler()
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));

    // SIGPIPE: 忽略
    sa.sa_handler = SIG_IGN;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGPIPE, &sa, NULL);

    // SIGALRM: 保留SA_RESTART,避免超时机制产生的SIGALRM中断系统调用
    sa.sa_handler = SIG_DFL;
    sa.sa_flags = SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);

    // SIGINT/SIGQUIT/SIGTERM: 优雅退出，统一用sigstop
    sa.sa_handler = sigstop;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, SIGTERM);
    sigaddset(&sa.sa_mask, SIGQUIT);
    sigaction(SIGINT, &sa, NULL);

    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, SIGINT);
    sigaddset(&sa.sa_mask, SIGQUIT);
    sigaction(SIGTERM, &sa, NULL);

    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, SIGINT);
    sigaddset(&sa.sa_mask, SIGTERM);
    sigaction(SIGQUIT, &sa, NULL);

    // SIGSEGV: 单独处理，极简且安全
    sa.sa_handler = sigstop;
    sa.sa_flags = SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
}

int main(void)
{
    init_signal_handler();

    init_log_level();

    init_watchdog();

    /* 初始化 xrssdk 媒体层(VI/VPSS/VENC/AI/AENC 按需建立) */
    if (XRS_OK != Xrs_Sdk_Init())
    {
        MAIN_LOG_E("Xrs_Sdk_Init failed");
    }
    MAIN_LOG_W("Xrs_Sdk_Init success");

    /* 初始化码流循环缓冲区: xrssdk 生产者写入, 录像消费端从此取流 */
    if (CQ_ADAPTER_OK != CQAdapter_Init())
    {
        MAIN_LOG_E("CQAdapter_Init failed");
    }
    MAIN_LOG_W("CQAdapter_Init success");

    /* 启动拇指相机 UI demo:
        * 从 xrssdk 子码流取 240x320 NV12(不编码) -> ui_video_refresh 推给 UI 框架
        * -> 合成整帧 RGB565 -> LCD 送显。非阻塞, UI 线程与取帧线程均在内部自建。 */
    ThumbCamDemo_Start();
    MAIN_LOG_W("ThumbCamDemo_Start success");

    RShellCmdInit();

    while (1)
    {
        sleep(60);
    }

    return 0;
}
