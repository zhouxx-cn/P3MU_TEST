#include <semaphore.h>
#include <signal.h>
#include <unistd.h>

#include "RShellCmd.h"
#include "mysystem.h"
#include "thumbcam_demo.h"

#include "CQAdapter.h"
#include "xrs_sdk.h"
#include "system_ctrl.h"
#include "watchdog_ctrl.h"
#include "input_key_ctrl.h"
#include "param_api.h"
#include "eventhub_app.h"
#include "thumcam_hsm.h"
#ifdef __SUPPORT_RTSP_DEBUG__
#include "rtsp_debug.h"
#endif
#include "net_api.h"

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
    init_signal_handler(); /* 初始化信号处理 */

    init_log_level(); /* 初始化日志级别 */

    watchdog_init(); /* 初始化看门狗 */

    param_init(); /* 初始化参数模块 */

    eventhub_app_init(); /* 初始化事件路由模块（注册全部常用事件） */

    input_key_ctrl_init(); /* 物理按键源：扫描/消抖/长按 → eventhub(0x02 KEY 域) */

    net_init(); /* 网络模块 */

    Xrs_Sdk_Init(); /* 初始化 xrssdk */

    CQAdapter_Init(); /* 初始化码流循环缓冲区 */

    ThumCam_HSM_Start(); /* 启动状态机 */

    /* 启动拇指相机 UI demo:
    * 从 xrssdk 子码流取 240x320 NV12(不编码) -> ui_video_refresh 推给 UI 框架
    * -> 合成整帧 RGB565 -> LCD 送显。非阻塞, UI 线程与取帧线程均在内部自建。 */
    ThumbCamDemo_Start();

    /* 样机（IPC 三键板）无电源键：上电直接模拟"电源键短按"驱动 HSM
     * 从 POWER_OFF 进入 WORKING，打通 UI↔eventhub↔HSM 全链路。
     * 真机（带电源键）删除本行，由 input_key_ctrl 的电源键事件开机。 */
    ThumCam_HSM_PostEvent(MSG_KEY_POWER_SHORT, NULL);

    RShellCmdInit(); /* 初始化 RShellCmd */

#ifdef __SUPPORT_RTSP_DEBUG__
    rtsp_debug_init(); /* 启动调试 RTSP 服务（SUPPORT_RTSP_DEBUG 开启时生效） */
#endif

    while (1)
    {
        sleep(60);
    }

    return 0;
}
