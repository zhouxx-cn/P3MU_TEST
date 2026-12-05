/**
 * @file    net_api.c
 * @brief   网络总管：初始化编排、WiFi/有线 网络仲裁、系统路由管理（照 IPC OperateRouterThreadProcess）、WiFi/蓝牙/有线 门面、shell/event 封装
 *
 * 设计要点：
 *   - net_api.c 统一管理 WiFi / 有线 / 蓝牙三个通道，向上提供 net_* 门面接口，
 *     对外只暴露 net_api.h，内部转发到 net_wifi_* / net_bt_* / net_eth_* 子模块；
 *   - 网络事件只投递 eventhub，不直接调用业务（由状态机订阅者桥接入队）；
 *   - 配置只读写 Param，不自建配置文件。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include "net_api.h"
#include "net_internal.h"
#include "param_api.h"
#include "common_pub.h"   /* ShellCmdOut / IsStringInCommand */
#include "mysystem.h"     /* mysystem */
#include "global_macro.h" /* PRT_TID_NAME（路由检查线程命名） */

/* 当前网络通道缓存（net_get_cur_type 仲裁结果） */
static net_type_e g_cur_type = NET_TYPE_NONE;
static pthread_mutex_t g_type_lock = PTHREAD_MUTEX_INITIALIZER;

/* 路由检查线程：子模块状态变化置脏，线程周期兜底 */
static pthread_t g_route_tid;
static volatile int g_route_run = 0;
static volatile int g_route_dirty = 0;

/* ============================ shell / event 封装 ============================ */

int net_shell_cmd(const char *cmd, char *out, int out_size)
{
    int ret;

    if (cmd == NULL)
    {
        return -1;
    }
    if (out == NULL || out_size <= 0)
    {
        /* 无输出缓冲：等价于仅执行 */
        return net_shell_run(cmd);
    }

    /* 统一走 PUB 的 ShellCmdOut（内部 mysystem + 落盘重定向），不直接 popen/system */
    ret = ShellCmdOut(cmd, out, out_size);
    if (ret != 0)
    {
        NET_LOG_E("ShellCmdOut failed: %s", cmd);
        out[0] = '\0';
        return -1;
    }

    /* 去掉尾部换行/空白，便于调用方直接比较 */
    int len = (int)strlen(out);
    while (len > 0 && (out[len - 1] == '\n' || out[len - 1] == '\r' || out[len - 1] == ' ' || out[len - 1] == '\t'))
    {
        out[--len] = '\0';
    }

    return 0;
}

int net_shell_run(const char *cmd)
{
    int rc = 0;

    if (cmd == NULL)
    {
        return -1;
    }
    /* 统一走 PUB 的 mysystem（经 systemd 共享内存调度），不直接 system() */
    rc = mysystem(cmd);
    if (rc != 0)
    {
        NET_LOG_W("mysystem rc=%d: %s", rc, cmd);
    }
    return rc;
}

void net_publish(eventhub_event_id_t event_id, int32_t arg1, int32_t arg2)
{
    int ret = eventhub_publish_simple(event_id, arg1, arg2, NULL, 0);
    if (ret != EVENTHUB_OK)
    {
        NET_LOG_W("publish event 0x%08x failed: %d", event_id, ret);
    }
}

void net_publish_str(eventhub_event_id_t event_id, int32_t arg1, const char *str)
{
    int ret =
        eventhub_publish_simple(event_id, arg1, 0, (const void *)str, (str != NULL) ? (uint32_t)(strlen(str) + 1) : 0);
    if (ret != EVENTHUB_OK)
    {
        NET_LOG_W("publish event 0x%08x failed: %d", event_id, ret);
    }
}

/* ============================ 网络仲裁 ============================ */

/**
 * @brief  纯计算当前网络通道类型（有线优先，其次 WiFi，否则无）
 */
static net_type_e net_arbitrate(void)
{
    net_type_e new_type = NET_TYPE_NONE;
    net_wifi_status_t wifi_st;
    int has_ip = 0;

    memset(&wifi_st, 0, sizeof(wifi_st));

#ifdef __SUPPORT_ETH_WIRED__
    {
        net_eth_status_t est;
        memset(&est, 0, sizeof(est));
        if (net_eth_get_status(&est) == 0 && est.link == 1 && est.ip[0] != '\0')
        {
            new_type = NET_TYPE_ETH; /* 有线优先 */
            has_ip = 1;
        }
    }
#endif

    if (!has_ip)
    {
        if (net_wifi_get_status(&wifi_st) == 0 && wifi_st.connected == 1 && wifi_st.ip[0] != '\0')
        {
            new_type = NET_TYPE_WIFI;
        }
    }

    return new_type;
}

/**
 * @brief  提交仲裁结果：diff 后发布 NET_TYPE_CHANGED（类型不变不发事件）
 */
static void net_type_commit(net_type_e new_type)
{
    int changed;

    pthread_mutex_lock(&g_type_lock);
    changed = (new_type != g_cur_type);
    if (changed)
    {
        g_cur_type = new_type;
    }
    pthread_mutex_unlock(&g_type_lock);

    if (changed)
    {
        NET_LOG_I("net type changed -> %d", new_type);
        net_publish(EVENTHUB_EV_NET_TYPE_CHANGED, (int32_t)new_type, 0);
    }
}

net_type_e net_get_cur_type(void)
{
    net_type_e type;

    pthread_mutex_lock(&g_type_lock);
    type = g_cur_type;
    pthread_mutex_unlock(&g_type_lock);
    return type;
}

int net_get_ip_addr(char *ip_buf, int out_size)
{
    net_type_e type;
    net_wifi_status_t wifi_st;

    if (ip_buf == NULL || out_size <= 0)
    {
        return -1;
    }
    ip_buf[0] = '\0';

    type = net_get_cur_type();
    if (type == NET_TYPE_WIFI)
    {
        memset(&wifi_st, 0, sizeof(wifi_st));
        if (net_wifi_get_status(&wifi_st) == 0)
        {
            snprintf(ip_buf, (size_t)out_size, "%s", wifi_st.ip);
            return 0;
        }
    }
#ifdef __SUPPORT_ETH_WIRED__
    else if (type == NET_TYPE_ETH)
    {
        net_eth_status_t est;
        memset(&est, 0, sizeof(est));
        if (net_eth_get_status(&est) == 0)
        {
            snprintf(ip_buf, (size_t)out_size, "%s", est.ip);
            return 0;
        }
    }
#endif
    return -1;
}

/* ============================ 路由管理（照 IPC OperateRouterThreadProcess） ============================
 * 路由手术动作与 IPC 老项目 OperateRouterThreadProcess 完全一致（只做路由，不做 DNS/hosts）：
 *   1. operate_router delRoute eth0 + delRoute wlan0（先清两网卡路由）；
 *   2. route -n（调试打印路由表）；
 *   3. 按当前活跃通道 addRoute wlan0 / addRoute eth0（有线优先，同 net_arbitrate）；
 *   4. echo <1|3|0> > /tmp/.effect_net_card（1=有线 3=无线 0=无，标记当前有效网卡）；
 *   5. 清 ARP 缓存（IPC 同款命令，防切换后不能上外网）；
 *   6. route -n。
 * 触发条件（对齐 IPC）：网络类型变化 / IP 网卡更新（置脏）。
 * 防抖（对齐 IPC lan_break_count）：有线断开回落无线时，累计 5 次检测才切换，防网线抖动。
 */

#define ROUTE_PERIOD_S 1        /* 轮询周期（秒），同 IPC SelectSleepSec(1) */
#define ROUTE_FALLBACK_WAIT_N 5 /* 有线断开回落防抖次数，同 IPC lan_break_count>=5 */

#define OPERATE_ROUTER "/usr/sbin/operate_router"
/* 与 IPC global_string.h ClearARPCache 保持一致 */
#define CLEAR_ARP_CACHE_CMD "arp -n|awk '/^[1-9]/{print \"arp -d  \" $1}'"

/**
 * @brief  路由手术：清两网卡路由 → 加活跃通道路由 → 标记有效网卡 → 清 ARP
 * @param  type 当前活跃网络通道（net_arbitrate 结果）
 */
static void net_apply_route(net_type_e type)
{
    NET_LOG_I("route apply -> %d", type);

    net_shell_run(OPERATE_ROUTER " delRoute eth0");
    net_shell_run(OPERATE_ROUTER " delRoute wlan0");
    net_shell_run("route -n");

    if (type == NET_TYPE_WIFI)
    {
        net_shell_run(OPERATE_ROUTER " addRoute wlan0");
    }
    else if (type == NET_TYPE_ETH)
    {
        net_shell_run(OPERATE_ROUTER " addRoute eth0");
    }

    /* 设置路由后清 ARP 缓存，以免不能上外网（IPC 同款） */
    net_shell_run(CLEAR_ARP_CACHE_CMD);
    net_shell_run("route -n");
}

/**
 * @brief  路由检查线程：周期检测网络状态变化并更新整个系统路由
 *
 * 单线程串行做 仲裁→提交→路由手术，天然无锁重入；
 * 子模块（net_wifi/net_eth）状态变化只调 net_notify_link_changed 置脏，本线程 1s 内收敛，
 * 周期轮询兜底（IP 更新 / 网卡重启等未显式通知的情况）。
 */
static void *route_thread(void *arg)
{
    net_type_e applied = NET_TYPE_NONE; /* 已应用路由的通道快照 */
    int fallback_cnt = 0;

    (void)arg;
    PRT_TID_NAME("net_route_chk");
    NET_LOG_I("route check thread start");

    while (g_route_run)
    {
        net_type_e want = net_arbitrate();

        net_type_commit(want);

        if (want != applied)
        {
            /* 有线断开回落（ETH -> WIFI/NONE）防抖，其余变化立即生效（同 IPC） */
            int fallback = (applied == NET_TYPE_ETH && want != NET_TYPE_ETH);

            if (!fallback || ++fallback_cnt >= ROUTE_FALLBACK_WAIT_N)
            {
                net_apply_route(want);
                applied = want;
                fallback_cnt = 0;
                g_route_dirty = 0;
                NET_LOG_W("net_apply_route -> %d", want);
            }
            else
            {
                NET_LOG_W("eth break, wait %d/%d before fallback -> %d", fallback_cnt, ROUTE_FALLBACK_WAIT_N, want);
            }
        }
        else
        {
            fallback_cnt = 0;
            if (g_route_dirty)
            {
                /* IP/网卡更新等：通道不变也重刷路由（同 IPC bNeedUpdateRouter） */
                g_route_dirty = 0;
                net_apply_route(want);
                NET_LOG_W("net_apply_route -> %d", want);
            }
        }

        sleep(ROUTE_PERIOD_S);
    }

    NET_LOG_I("route check thread exit");
    return NULL;
}

static int net_route_start(void)
{
    int ret;

    if (g_route_run)
    {
        return 0;
    }
    g_route_run = 1;

    ret = pthread_create(&g_route_tid, NULL, route_thread, NULL);
    if (ret != 0)
    {
        NET_LOG_E("create route thread failed: %d", ret);
        g_route_run = 0;
        return -1;
    }
    return 0;
}

static void net_route_stop(void)
{
    if (!g_route_run)
    {
        return;
    }
    g_route_run = 0;
    pthread_join(g_route_tid, NULL);
    NET_LOG_I("route check thread stopped");
}

/* ============================ WiFi 门面（转发到 net_wifi_*） ============================ */

net_wifi_mode_e net_get_wifi_mode(void)
{
    return net_wifi_get_mode();
}

int net_sta_connect(const char *ssid, const char *passwd)
{
    return net_wifi_sta_connect(ssid, passwd);
}

int net_sta_disconnect(void)
{
    return net_wifi_sta_disconnect();
}

int net_scan(net_wifi_ap_t *aps, int max_cnt)
{
    return net_wifi_scan(aps, max_cnt);
}

int net_get_wifi_status(net_wifi_status_t *st)
{
    return net_wifi_get_status(st);
}

int net_set_ap_switch(int on)
{
    return net_wifi_set_ap_switch(on);
}

int net_get_ap_switch(void)
{
    return net_wifi_get_ap_switch();
}

/* ============================ 生命周期 ============================ */

int net_init(void)
{
    int ret = 0;
    NET_LOG_I("net init start");

    ret = net_wifi_init();
    if (ret != 0)
    {
        NET_LOG_E("net_wifi_init failed: %d", ret);
        return -1;
    }

#ifdef __SUPPORT_ETH_WIRED__
    ret = net_eth_init();
    if (ret != 0)
    {
        NET_LOG_W("net_eth_init failed: %d (eth disabled)", ret);
    }
#endif

    ret = net_route_start();
    if (ret != 0)
    {
        NET_LOG_E("net_route_start failed: %d", ret);
        net_wifi_uninit();
        return -1;
    }

    NET_LOG_I("net init ok");
    return 0;
}

/* ============ 状态机/业务 对外生命周期接口（详见 README） ============ */

int net_on_sleep(void)
{
    /* 休眠：关 WiFi + 蓝牙（拇指相机休眠态不需要联网） */
    NET_LOG_I("net on_sleep: wifi + bt off");
    net_wifi_sleep();
#ifdef __SUPPORT_AIC_BLUETOOTH__
    net_bt_stop();
#endif
    return 0;
}

int net_on_wake(void)
{
    /* 唤醒：按用户开关恢复 WiFi(AP)；蓝牙由状态机按工作态用 net_bt_start/stop 控制 */
    NET_LOG_I("net on_wake: restore wifi by ap_switch");
    return net_wifi_wake();
}

void net_uninit(void)
{
    net_route_stop();

#ifdef __SUPPORT_ETH_WIRED__
    net_eth_uninit();
#endif

    net_wifi_uninit();

    pthread_mutex_lock(&g_type_lock);
    g_cur_type = NET_TYPE_NONE;
    pthread_mutex_unlock(&g_type_lock);

    NET_LOG_I("net uninit done");
}

/* 子模块状态变化后置脏，路由检查线程 1s 内收敛（轻量、可任意上下文调用） */
void net_notify_link_changed(void)
{
    g_route_dirty = 1;
}

/* ============================ 调试接口（RShell netinfo） ============================ */

void net_debug_dump(void)
{
    net_wifi_status_t wst;
    net_type_e type;
    char ip[16] = {0};

    type = net_get_cur_type();
    net_get_ip_addr(ip, (int)sizeof(ip));

    memset(&wst, 0, sizeof(wst));
    net_wifi_get_status(&wst);

    OPEN_LOG_W("=============== net info ===============\n");
    OPEN_LOG_W("net type : %s\n", (type == NET_TYPE_ETH) ? "ETH" : (type == NET_TYPE_WIFI) ? "WIFI" : "NONE");
    OPEN_LOG_W("ip       : %s\n", ip);
    OPEN_LOG_W("wifi mode: %s\n", (wst.mode == NET_WIFI_MODE_AP)    ? "AP"
                                  : (wst.mode == NET_WIFI_MODE_STA) ? "STA"
                                                                    : "OFF");
    OPEN_LOG_W("wifi conn: %d  ssid: %s  rssi: %d\n", wst.connected, wst.ssid, wst.rssi);
    OPEN_LOG_W("ap_switch: %d\n", net_wifi_get_ap_switch());

#ifdef __SUPPORT_AIC_BLUETOOTH__
    {
        net_bt_status_t bst;
        memset(&bst, 0, sizeof(bst));
        net_bt_get_status(&bst);
        OPEN_LOG_W("bt       : %s  name: %s\n",
                   (bst.status == NET_BT_STATUS_CONNECTED) ? "CONNECTED"
                   : (bst.status == NET_BT_STATUS_ON)      ? "ON"
                                                           : "OFF",
                   bst.name);
    }
#else
    OPEN_LOG_W("bt       : not supported\n");
#endif

#ifdef __SUPPORT_ETH_WIRED__
    {
        net_eth_status_t est;
        memset(&est, 0, sizeof(est));
        net_eth_get_status(&est);
        OPEN_LOG_W("eth      : link=%d speed=%d ip=%s mac=%s\n", est.link, est.speed, est.ip, est.mac);
    }
#endif
    OPEN_LOG_W("=======================================\n");
}
