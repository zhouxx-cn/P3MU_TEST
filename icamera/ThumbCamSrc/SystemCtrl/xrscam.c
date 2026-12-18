#include <semaphore.h>
#include <signal.h>
#include <unistd.h>

#include "RShellCmd.h"
#include "mysystem.h"

#include "CQAdapter.h"
#include "sysctrl_ui.h"
#include "system_ctrl.h"
#include "watchdog_ctrl.h"
#include "sysctrl_common.h"
#include "param_api.h"
#include "param_apply.h" /* 参数语义层：启动挂载（缺键补默认 + 越界 clamp） */
#include "eventhub_app.h"
#include "storage_ctrl.h"
#include "filemng_ctrl.h"
#include "rec_ctrl.h"
#include "thumcam_hsm.h"
#include "xrs_sdk.h"
#include "xrs_video.h"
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

    sysctrl_init(); /* 初始化系统控制模块 */

    param_init(); /* 初始化参数模块 */
    param_apply_init(); /* 参数语义层挂载：缺键补默认 + 越界 clamp（须在 XrsSdk init 前完成补键） */

    eventhub_app_init(); /* 初始化事件路由模块（注册全部常用事件） */

    net_init(); /* 网络模块 */

    Xrs_Sdk_Init(); /* 初始化 xrssdk */

    CQAdapter_Init(); /* 初始化码流循环缓冲区 */

    ThumCam_HSM_Start(); /* 启动状态机 */

    (void)storage_ctrl_init(); /* SD 卡存储管理（storagemng 检测线程 + SDK→业务事件桥）
                                * 失败不阻断主流程：storage_ctrl 内部已打 ERROR 日志，
                                * 缺失时录像/拍照落盘失败由业务侧 SD_ERROR 事件兜底 */

    (void)rec_ctrl_init(); /* 录像管理（recordmng MediaOps 注入 + SDK 事件注册）
                            * 仅初始化，不建任务；录像任务由 HSM/RShell 按需启停 */

    (void)filemng_ctrl_init(); /* 文件索引管理（DTCF 命名/登记/空间监测/断电修复）
                                * 须在 rec_ctrl_init 后（订阅 RECMNG FILE_END 事件）；
                                * filemng 就绪由 SD_INSERT 事件驱动，此处仅建桥 */

    sysctrl_ui_init(); /* 初始化 UI 模块 */

    RShellCmdInit(); /* 初始化 RShellCmd */

#ifdef __SUPPORT_RTSP_DEBUG__
    rtsp_debug_init(); /* 启动调试 RTSP 服务（SUPPORT_RTSP_DEBUG 开启时生效） */
#endif

#if 1
    /* 样机（IPC 三键板）无电源键：上电直接模拟"电源键短按"驱动 HSM
     * 从 POWER_OFF 进入 WORKING，打通 UI↔eventhub↔HSM 全链路。
     * 真机（带电源键）删除本行，由 input_key_ctrl 的电源键事件开机。 */
    ThumCam_HSM_PostEvent(MSG_KEY_POWER_SHORT, NULL, 0);

    /* 开启主码流编码, 音视频帧开始进入 CircleQueue 供录像消费。
    * 注: 生产环境应由录像状态机按需启停, 此处为打通链路在启动时常开。 */
    // Xrs_Video_StartEncode();
#endif

    while (1)
    {
        sleep(60);
    }

    return 0;
}
