/**
 * @file    net_wifi.c
 * @brief   WiFi 子模块：STA 连接/扫描、AP 启停、模式切换（stop→start 互斥）
 *
 * 实现说明：
 *   - STA 走 wpa_supplicant + wpa_cli 运行时编程网络
 *     连接建立后 udhcpc 获取 IP；AP 走 hostapd；
 *   - STA 配置（SSID/密码）读写 param，AP 配置写死固件宏；
 *   - STA 与 AP 不能同时运行，net_wifi_set_mode 固定流程：stop 当前 → start 目标；
 *   - 事件只投递 eventhub。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include "net_api.h"
#include "net_internal.h"
#include "param_api.h"
#include "common_pub.h"      /* IsProductMode */
#include "global_filepath.h" /* PRODUCTTEST_WIFI_FILE */
#include "global_macro.h"    /* PRT_TID_NAME（连接监控线程命名） */

/* 运行时命令路径（不同平台可能需调整，集中在此便于移植） */
#define WPA_CTRL_IFACE "wlan0"
#define WPA_SUPPLICANT "wpa_supplicant"
#define WPA_CLI "wpa_cli"
#define HOSTAPD "hostapd"
#define UDHCPC "udhcpc"
#define UDHCPD "udhcpd"

#define DEFAULT_AP_IPADDR "223.223.100.1"
#define DEFAULT_AP_NETMASK "255.255.255.0"
#define DEFAULT_AP_GATEWAY "223.223.100.1"

#define HOSTAPD_CONF_PATH "/mnt/mtd/config/hostapd.conf"
#define UDHCPD_CONF_PATH "/mnt/mtd/config/udhcpd.conf"
#define RUN_WPA_SUPPLICANT "wpa_supplicant -B -iwlan0 -Dnl80211 -c /mnt/mtd/etc/wifi/wpa.conf -f /tmp/wpa.log"

/* param 配置 section/key
 * 注意：不保存 WiFi 模式（启动默认关 WiFi、不记忆模式），模式由产测/用户开关/APP 运行时决定。
 * 仅持久化：STA 连接配置（ssid/passwd/dhcp）与用户 AP 开关（ap_switch）。
 */
#define WIFI_PARAM_SECTION "wifi"
#define WIFI_KEY_SSID "ssid"
#define WIFI_KEY_PASSWD "passwd"
#define WIFI_KEY_DHCP "dhcp"
#define WIFI_KEY_AP_SWITCH "ap_switch"

static pthread_mutex_t g_wifi_lock = PTHREAD_MUTEX_INITIALIZER;
static net_wifi_mode_e g_mode = NET_WIFI_MODE_NONE;
static int g_connected = 0;
static char g_cur_ssid[33] = {0};
static char g_cur_ip[16] = {0};
static int g_cur_rssi = 0;

/* ============================ 内部：配置读写 ============================ */

static int wifi_param_get_int(const char *key, int def)
{
    return param_get_value_int(WIFI_PARAM_SECTION, key, def);
}

static int wifi_param_set_str(const char *key, const char *val)
{
    if (param_set_value_str(WIFI_PARAM_SECTION, key, (val != NULL) ? val : "") != 0)
    {
        return -1;
    }
    return param_save();
}

/* ============================ 内部：STA ============================ */
/**
 * @brief  wpa_cli 参数转义（对齐 IPC convertSpecialCharInString：逐字符前加反斜杠）
 * @param[in]  src       原始字符串
 * @param[out] dst       转义后缓冲
 * @param[in]  dst_size  缓冲长度（至少 2*strlen(src)+1）
 * @note   配合命令里的 \"...\" 引号，保证 psk/ssid 中特殊字符原样传给 wpa_cli。
 */
static void sta_escape_str(const char *src, char *dst, size_t dst_size)
{
    size_t i;
    size_t j = 0;

    if (src == NULL || dst == NULL || dst_size == 0)
    {
        return;
    }

    for (i = 0; src[i] != '\0'; i++)
    {
        if (j + 3 > dst_size) /* 需容纳 '\' + 字符 + 结尾 */
        {
            break;
        }
        dst[j++] = '\\';
        dst[j++] = src[i];
    }
    dst[j] = '\0';
}

/**
 * @brief  wpa_cli 运行时编程网络并使能（对齐 IPC wifi_set_conn_cfg，modules/wifi/wifi.c）
 * @param[in] ssid   目标 SSID（1~32 字节）
 * @param[in] passwd WPA-PSK 密码（8~63 字节）；空串按开放网络处理
 * @return 0 成功，-1 参数非法
 * @note   流程：清旧网络 → add_network → key_mgmt/psk → scan_ssid/priority → ssid
 *         → save_config → enable_network 0；psk/ssid 设置失败回退 iwpriv（同 IPC）。
 */
static int sta_apply_conn_cfg(const char *ssid, const char *passwd)
{
    char cmd[512] = {0};
    char out[64] = {0};
    char esc_ssid[96] = {0};
    char esc_psk[160] = {0};
    int net_cnt;
    int i;
    int use_psk;

    if (ssid == NULL || ssid[0] == '\0' || strlen(ssid) > 32)
    {
        NET_LOG_E("sta apply: ssid invalid");
        return -1;
    }

    use_psk = (passwd != NULL && passwd[0] != '\0') ? 1 : 0;
    if (use_psk)
    {
        size_t psk_len = strlen(passwd);
        if (psk_len < 8 || psk_len > 63)
        {
            NET_LOG_E("sta apply: psk len %d invalid (need 8..63)", (int)psk_len);
            return -1;
        }
    }

    /* 1. 清掉所有旧网络（同 IPC：list_networks 行数-2 即网络个数，逐个禁用+删除） */
    net_shell_cmd(WPA_CLI " -i " WPA_CTRL_IFACE " list_networks | wc -l", out, sizeof(out));
    net_cnt = atoi(out) - 2;
    for (i = 0; i < net_cnt; i++)
    {
        snprintf(cmd, sizeof(cmd), "%s -i %s disable_network %d 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE, i);
        net_shell_run(cmd);
        snprintf(cmd, sizeof(cmd), "%s -i %s remove_network %d 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE, i);
        net_shell_run(cmd);
    }

    /* 2. 新增网络（旧网络清空后 id 固定为 0），轮询等条目生成（同 IPC 5×10ms） */
    net_shell_run(WPA_CLI " -i " WPA_CTRL_IFACE " add_network");
    for (i = 0; i < 5; i++)
    {
        memset(out, 0, sizeof(out));
        net_shell_cmd(WPA_CLI " -i " WPA_CTRL_IFACE " list_networks | wc -l", out, sizeof(out));
        if (atoi(out) - 2 > 0)
        {
            break;
        }
        usleep(10 * 1000);
    }

    /* 3. 加密：空密码=开放网络；否则 WPA-PSK（wpa_cli 失败回退 iwpriv，同 IPC） */
    if (!use_psk)
    {
        snprintf(cmd, sizeof(cmd), "%s -i %s set_network 0 key_mgmt \"NONE\"", WPA_CLI, WPA_CTRL_IFACE);
        net_shell_run(cmd);
    }
    else
    {
        sta_escape_str(passwd, esc_psk, sizeof(esc_psk));
        snprintf(cmd, sizeof(cmd), "%s -i %s set_network 0 psk \\\"%s\\\"", WPA_CLI, WPA_CTRL_IFACE, esc_psk);
        if (IsStringInCommand(cmd, "OK") != 1)
        {
            NET_LOG_W("wpa_cli set psk fail, fallback iwpriv");
            snprintf(cmd, sizeof(cmd), "iwpriv %s set WPAPSK=\"%s\"", WPA_CTRL_IFACE, esc_psk);
            net_shell_run(cmd);
        }
    }

    /* 4. 隐藏 SSID 也扫 + 最高优先级（同 IPC 固定下发） */
    snprintf(cmd, sizeof(cmd), "%s -i %s set_network 0 scan_ssid 1", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);
    snprintf(cmd, sizeof(cmd), "%s -i %s set_network 0 priority 1", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);

    /* 5. SSID（wpa_cli 失败回退 iwpriv，同 IPC） */
    sta_escape_str(ssid, esc_ssid, sizeof(esc_ssid));
    snprintf(cmd, sizeof(cmd), "%s -i %s set_network 0 ssid \\\"%s\\\"", WPA_CLI, WPA_CTRL_IFACE, esc_ssid);
    if (IsStringInCommand(cmd, "OK") != 1)
    {
        NET_LOG_W("wpa_cli set ssid fail, fallback iwpriv");
        snprintf(cmd, sizeof(cmd), "iwpriv %s set SSID=\"%s\"", WPA_CTRL_IFACE, esc_ssid);
        net_shell_run(cmd);
    }

    /* 6. 落盘 + 使能连接（同 IPC save_config / enable） */
    net_shell_run(WPA_CLI " -i " WPA_CTRL_IFACE " save_config");
    snprintf(cmd, sizeof(cmd), "%s -i %s enable_network 0", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);
    return 0;
}

/**
 * @brief  STA 连接建立后 udhcpc 获取 IP（对齐 P3MU auto_wifi.sh 参数）
 * @note   必须在 wpa_state=COMPLETED 后发起，否则重试次数耗尽拿不到租约；
 *         后台执行不阻塞调用方，空 IP 时由监控线程重试兜底。
 */
static void sta_dhcp_start(void)
{
    char cmd[128] = {0};

    snprintf(cmd, sizeof(cmd), "killall %s 2>/dev/null", UDHCPC);
    net_shell_run(cmd);
    snprintf(cmd, sizeof(cmd), "%s -i %s -t 3 -T 3 -A 3 -f -q -n &", UDHCPC, WPA_CTRL_IFACE);
    net_shell_run(cmd);
    NET_LOG_I("sta dhcp request on %s", WPA_CTRL_IFACE);
}

static int sta_start(void)
{
    char ssid[33] = {0};
    char passwd[65] = {0};
    char cmd[128] = {0};
    int i;

    param_get_value_str(WIFI_PARAM_SECTION, WIFI_KEY_SSID, "", ssid, sizeof(ssid));
    param_get_value_str(WIFI_PARAM_SECTION, WIFI_KEY_PASSWD, "", passwd, sizeof(passwd));

    if (ssid[0] == '\0')
    {
        NET_LOG_W("sta start but no ssid configured, skip");
        return -1; /* 无配置，不拉起 STA */
    }

    snprintf(cmd, sizeof(cmd), "ifconfig %s up", WPA_CTRL_IFACE);
    net_shell_run(cmd);

    if (net_shell_run(RUN_WPA_SUPPLICANT) != 0)
    {
        NET_LOG_E("start %s failed", WPA_SUPPLICANT);
        return -1;
    }

    /* 等 wpa_cli 控制通道就绪（wpa_supplicant -B 拉起后 ctrl_iface 需短暂时间） */
    for (i = 0; i < 10; i++)
    {
        if (IsStringInCommand(WPA_CLI " -i " WPA_CTRL_IFACE " status", "wpa_state") == 1)
        {
            break;
        }
        usleep(100 * 1000);
    }
    if (i >= 10)
    {
        NET_LOG_E("wpa_cli ctrl iface not ready");
        return -1;
    }

    /* wpa_cli 运行时编程网络（对齐 IPC wifi_set_conn_cfg）；
     * 连接建立后由监控线程发起 DHCP 获取 IP */
    if (sta_apply_conn_cfg(ssid, passwd) != 0)
    {
        return -1;
    }

    snprintf(g_cur_ssid, sizeof(g_cur_ssid), "%s", ssid);
    NET_LOG_I("sta started, target ssid=%s", ssid);
    return 0;
}

static int sta_stop(void)
{
    char cmd[128] = {0};

    if (IsStringInCommand("ps", WPA_SUPPLICANT))
    {
        snprintf(cmd, sizeof(cmd), "killall %s 2>/dev/null", WPA_SUPPLICANT);
        net_shell_run(cmd);
    }

    if (IsStringInCommand("ps", UDHCPC))
    {
        snprintf(cmd, sizeof(cmd), "killall %s 2>/dev/null", UDHCPC);
        net_shell_run(cmd);
    }

    snprintf(cmd, sizeof(cmd), "%s -i %s disconnect 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);

    g_connected = 0;
    g_cur_ssid[0] = '\0';
    g_cur_ip[0] = '\0';
    g_cur_rssi = 0;
    NET_LOG_I("sta stopped");
    return 0;
}

/* ============================ 内部：AP ============================ */

static int ap_write_conf(void)
{
    FILE *fp = NULL;

    fp = fopen(HOSTAPD_CONF_PATH, "w");
    if (fp == NULL)
    {
        NET_LOG_E("open %s failed", HOSTAPD_CONF_PATH);
        return -1;
    }

    fprintf(fp, "interface=%s\n", WPA_CTRL_IFACE);
    fprintf(fp, "driver=nl80211\n");
    fprintf(fp, "ssid=%s\n", NET_WIFI_AP_SSID); /* 固件固化，UI 不可改 */
    fprintf(fp, "hw_mode=g\n");
    fprintf(fp, "channel=6\n");
    fprintf(fp, "wpa=2\n");
    fprintf(fp, "wpa_passphrase=%s\n", NET_WIFI_AP_PASSWD); /* 固件固化 */
    fprintf(fp, "wpa_key_mgmt=WPA-PSK\n");
    fprintf(fp, "rsn_pairwise=CCMP\n");
    fclose(fp);
    return 0;
}

static int ap_start(void)
{
    char cmd[128] = {0};
    if (ap_write_conf() != 0)
    {
        return -1;
    }

    //等待wlan0起来，再往后执行
    if (0 == IsStringInCommand("ifconfig ", WPA_CTRL_IFACE))
    {
        snprintf(cmd, sizeof(cmd), "ifconfig %s up", WPA_CTRL_IFACE);
        net_shell_run(cmd);

        int nTryCnt = 3;
        while (nTryCnt-- > 0)
        {
            if (0 == IsStringInCommand("ifconfig ", WPA_CTRL_IFACE))
            {
                usleep(500000);
                continue;
            }
            break;
        }
    }

    /* 配置AP默认IP地址 */
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "ifconfig %s %s netmask %s", WPA_CTRL_IFACE, DEFAULT_AP_IPADDR, DEFAULT_AP_NETMASK);
    net_shell_run(cmd);

    /* 配置AP默认网关 */
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "route add default gw %s", DEFAULT_AP_GATEWAY);
    net_shell_run(cmd);

    /* 启动 HOSTAPD 服务 */
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s %s &", HOSTAPD, HOSTAPD_CONF_PATH);
    net_shell_run(cmd);

    /* 启动 UDHCPD 服务 */
    CreateFile("/tmp/udhcpd.leases");
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s -f %s &", UDHCPD, UDHCPD_CONF_PATH);
    net_shell_run(cmd);

    NET_LOG_I("ap started ssid=%s", NET_WIFI_AP_SSID);
    return 0;
}

static int ap_stop(void)
{
    char cmd[128] = {0};
    if (IsStringInCommand("ps", HOSTAPD))
    {
        snprintf(cmd, sizeof(cmd), "killall %s 2>/dev/null", HOSTAPD);
        net_shell_run(cmd);
    }

    if (IsStringInCommand("ps", UDHCPD))
    {
        snprintf(cmd, sizeof(cmd), "killall %s 2>/dev/null", UDHCPD);
        net_shell_run(cmd);
    }

    g_cur_ip[0] = '\0';
    NET_LOG_I("ap stopped");
    return 0;
}

/* ============================ 内部：模式切换 ============================ */

static int mode_stop(net_wifi_mode_e mode)
{
    switch (mode)
    {
    case NET_WIFI_MODE_STA:
        return sta_stop();
    case NET_WIFI_MODE_AP:
        return ap_stop();
    case NET_WIFI_MODE_NONE:
    default:
        return 0;
    }
}

static int mode_start(net_wifi_mode_e mode)
{
    switch (mode)
    {
    case NET_WIFI_MODE_STA:
        return sta_start();
    case NET_WIFI_MODE_AP:
        return ap_start();
    case NET_WIFI_MODE_NONE:
    default:
        return 0;
    }
}

/* ============================ 连接监控线程（模块唯一常驻线程） ============================
 * 职责：
 *   - 周期（默认 2s）轮询 wpa_supplicant 状态，检测连接/断开/信号/IP 变化；
 *   - 状态去重后才投递 eventhub 事件（避免抖动刷事件总线）；
 *   - 连接建立后发起 udhcpc 获取 IP，空 IP 时重试兜底；
 *   - 检测到断开按策略自动重连（当前策略：STA 模式下简单重试）。
 */

#define MONITOR_PERIOD_S 2  /* 轮询周期 */
#define RECONNECT_AFTER_N 3 /* 连续 N 次检测到断开后触发一次重连 */
#define DHCP_RETRY_N 5      /* 已连接但连续 N 次无 IP 则重发 DHCP（udhcpc 早退兜底） */

static pthread_t g_tid;
static volatile int g_run = 0;
static pthread_mutex_t g_mon_lock = PTHREAD_MUTEX_INITIALIZER;

/* 上一次状态快照（去重用） */
static int g_last_connected = -1;
static char g_last_ip[16] = {0};
static int g_disconnect_cnt = 0;
static int g_noip_cnt = 0;

/* 读 STA 当前 wpa 状态与 IP */
static void mon_read_sta_state(int *connected, char *ip, int ip_size, int *rssi)
{
    char out[256] = {0};
    char cmd[128] = {0};

    *connected = 0;
    if (ip != NULL && ip_size > 0)
    {
        ip[0] = '\0';
    }
    if (rssi != NULL)
    {
        *rssi = 0;
    }

    /* wpa_cli status: wpa_state=COMPLETED / DISCONNECTED */
    if (IsStringInCommand("wpa_cli status", "COMPLETED") == 1)
    {
        *connected = 1;
    }

    if (*connected)
    {
        /* 取 wlan0 IP */
        snprintf(cmd, sizeof(cmd), "ifconfig %s 2>/dev/null | grep 'inet addr' | awk '{print $2}' | cut -d: -f2",
                 WPA_CTRL_IFACE);
        net_shell_cmd(cmd, out, sizeof(out));
        if (out[0] != '\0' && ip != NULL)
        {
            snprintf(ip, (size_t)ip_size, "%.15s", out);
        }

        /* 取信号强度：signal_poll 输出 RSSI=-xx */
        if (rssi != NULL)
        {
            memset(out, 0, sizeof(out));
            snprintf(cmd, sizeof(cmd), "%s -i %s signal_poll 2>/dev/null | grep RSSI | cut -d= -f2", WPA_CLI,
                     WPA_CTRL_IFACE);
            net_shell_cmd(cmd, out, sizeof(out));
            if (out[0] != '\0')
            {
                *rssi = atoi(out);
            }
        }
    }
}

static void *monitor_thread(void *arg)
{
    (void)arg;

    PRT_TID_NAME("net_wifi_mon");
    NET_LOG_I("wifi monitor thread start");

    while (g_run)
    {
        net_wifi_mode_e mode = net_wifi_get_mode();

        if (mode == NET_WIFI_MODE_STA)
        {
            int connected = 0;
            int rssi = 0;
            char ip[16] = {0};

            mon_read_sta_state(&connected, ip, sizeof(ip), &rssi);

            /* 同步状态全局变量供 net_wifi_get_status 查询（g_last_* 是事件去重快照，两者独立） */
            pthread_mutex_lock(&g_wifi_lock);
            g_connected = connected;
            snprintf(g_cur_ip, sizeof(g_cur_ip), "%s", ip);
            g_cur_rssi = rssi;
            pthread_mutex_unlock(&g_wifi_lock);

            pthread_mutex_lock(&g_mon_lock);
            /* 连接状态变化（去重） */
            if (connected != g_last_connected)
            {
                g_last_connected = connected;
                if (connected)
                {
                    net_wifi_status_t st;
                    memset(&st, 0, sizeof(st));
                    net_wifi_get_status(&st);
                    net_publish_str(EVENTHUB_EV_WIFI_CONNECTED, 0, st.ssid);
                    g_disconnect_cnt = 0;
                    sta_dhcp_start(); /* 连接建立（COMPLETED）后才发起 DHCP */
                }
                else
                {
                    net_publish(EVENTHUB_EV_WIFI_DISCONNECTED, 0, 0);
                }
                net_notify_link_changed(); /* 变化才置脏刷新路由，避免周期重刷 */
            }

            /* IP 变化（去重） */
            if (strcmp(ip, g_last_ip) != 0)
            {
                snprintf(g_last_ip, sizeof(g_last_ip), "%s", ip);
                if (ip[0] != '\0')
                {
                    net_publish_str(EVENTHUB_EV_NET_IP_CHANGED, 0, ip);
                }
                net_notify_link_changed(); /* IP 更新需重刷路由（网关可能变化） */
            }

            /* 已连接但无 IP：重发 DHCP 兜底（udhcpc 重试耗尽早退时的补偿） */
            if (connected && ip[0] == '\0')
            {
                g_noip_cnt++;
                if (g_noip_cnt >= DHCP_RETRY_N)
                {
                    g_noip_cnt = 0;
                    NET_LOG_W("sta connected but no ip, retry dhcp");
                    sta_dhcp_start();
                }
            }
            else
            {
                g_noip_cnt = 0;
            }

            /* 断开计数 + 自动重连 */
            if (!connected)
            {
                g_disconnect_cnt++;
                if (g_disconnect_cnt == RECONNECT_AFTER_N)
                {
                    NET_LOG_W("wifi disconnected, try reconnect");
                    net_wifi_sta_disconnect();
                    /* 简单重连：重新拉起 STA（配置已在 param） */
                    net_wifi_set_mode(NET_WIFI_MODE_NONE);
                    net_wifi_set_mode(NET_WIFI_MODE_STA);
                }
            }
            pthread_mutex_unlock(&g_mon_lock);
        }
        else
        {
            /* 非 STA 模式：复位快照，避免切回时误判 */
            pthread_mutex_lock(&g_mon_lock);
            g_last_connected = -1;
            g_last_ip[0] = '\0';
            g_disconnect_cnt = 0;
            g_noip_cnt = 0;
            pthread_mutex_unlock(&g_mon_lock);
        }

        sleep(MONITOR_PERIOD_S);
    }

    NET_LOG_I("wifi monitor thread exit");
    return NULL;
}

/**
 * @brief  产测模式：从 (SdTypeNetCfg.ini) 读 WiFi 账号密码并走 STA 连接
 * @return 0 已发起 STA 连接，-1 失败（无文件/无 SSID）
 */
static int net_wifi_protest_connect(void)
{
    cfg_handle_t *cfg;
    char ssid[128] = {0};
    char passwd[128] = {0};
    int ret;

    /* 用 Param 的 ini 解析器读产测文件：独立实例 + 只读加载，
     * 不触碰主配置 Edvr.cfg（勿用 param_load 重绑单例）。禁止自写 fopen 解析。 */
    cfg = cfg_new_instance();
    if (cfg == NULL)
    {
        NET_LOG_E("protest: cfg_new_instance failed");
        return -1;
    }

    ret = cfg_load_file_ro(cfg, PRODUCTTEST_WIFI_FILE);
    if (ret != CFG_OK && ret != CFG_ERR_EMPTY_FILE)
    {
        NET_LOG_W("protest: load %s failed (%d)", PRODUCTTEST_WIFI_FILE, ret);
        cfg_release_instance(cfg);
        return -1;
    }

    cfg_get_value_str(cfg, "INet_Cfg", "Wlan_SSID", "", ssid, sizeof(ssid));
    cfg_get_value_str(cfg, "INet_Cfg", "Wlan_Key", "", passwd, sizeof(passwd));
    cfg_unload_file(cfg);
    cfg_release_instance(cfg);

    if (ssid[0] == '\0')
    {
        NET_LOG_W("protest: no Wlan_SSID in %s", PRODUCTTEST_WIFI_FILE);
        return -1;
    }

    NET_LOG_I("protest STA connect: ssid=%s", ssid);
    return net_wifi_sta_connect(ssid, passwd);
}

/* ============================ 对外接口 ============================ */

net_wifi_mode_e net_wifi_get_mode(void)
{
    net_wifi_mode_e mode;

    pthread_mutex_lock(&g_wifi_lock);
    mode = g_mode;
    pthread_mutex_unlock(&g_wifi_lock);
    return mode;
}

int net_wifi_set_mode(net_wifi_mode_e mode)
{
    net_wifi_mode_e cur;
    int ret = 0;

    if (mode < NET_WIFI_MODE_NONE || mode > NET_WIFI_MODE_AP)
    {
        return -1;
    }

    pthread_mutex_lock(&g_wifi_lock);
    cur = g_mode;
    if (cur == mode)
    {
        pthread_mutex_unlock(&g_wifi_lock);
        return 0; /* 自切换空操作 */
    }

    /* 先 stop 当前 */
    if (cur != NET_WIFI_MODE_NONE)
    {
        mode_stop(cur);
    }

    /* 再 start 目标 */
    if (mode != NET_WIFI_MODE_NONE)
    {
        ret = mode_start(mode);
        if (ret != 0)
        {
            /* 失败保持 NONE，无半开状态 */
            g_mode = NET_WIFI_MODE_NONE;
            g_connected = 0;
            pthread_mutex_unlock(&g_wifi_lock);
            NET_LOG_E("start mode %d failed, keep NONE", mode);
            return -1;
        }
    }

    g_mode = mode;
    g_connected = (mode == NET_WIFI_MODE_AP) ? 1 : 0;
    pthread_mutex_unlock(&g_wifi_lock);

    /* 不持久化 WiFi 模式：启动默认关 WiFi、不记忆模式 */

    NET_LOG_I("wifi mode -> %d", mode);
    net_publish(EVENTHUB_EV_WIFI_MODE_CHANGED, (int32_t)mode, 0);
    if (mode == NET_WIFI_MODE_AP)
    {
        net_publish(EVENTHUB_EV_WIFI_AP_STARTED, 0, 0);
    }

    return 0;
}

int net_wifi_sta_connect(const char *ssid, const char *passwd)
{
    if (ssid == NULL || ssid[0] == '\0')
    {
        return -1;
    }

    /* 配置写入 param */
    if (wifi_param_set_str(WIFI_KEY_SSID, ssid) != 0 ||
        wifi_param_set_str(WIFI_KEY_PASSWD, (passwd != NULL) ? passwd : "") != 0)
    {
        NET_LOG_E("save sta config failed");
        return -1;
    }

    /* 若当前不在 STA 模式，切到 STA；已在 STA 则重启 wpa 应用新配置 */
    if (net_wifi_get_mode() != NET_WIFI_MODE_STA)
    {
        return net_wifi_set_mode(NET_WIFI_MODE_STA);
    }
    return sta_start();
}

int net_wifi_sta_disconnect(void)
{
    char cmd[128] = {0};

    snprintf(cmd, sizeof(cmd), "%s -i %s disconnect 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);

    pthread_mutex_lock(&g_wifi_lock);
    g_connected = 0;
    g_cur_ip[0] = '\0';
    pthread_mutex_unlock(&g_wifi_lock);

    net_publish(EVENTHUB_EV_WIFI_DISCONNECTED, 0, 0);
    net_notify_link_changed();
    return 0;
}

int net_wifi_scan(net_wifi_ap_t *aps, int max_cnt)
{
    char out[4096] = {0};
    char cmd[128] = {0};
    int count = 0;

    if (aps == NULL || max_cnt <= 0)
    {
        return -1;
    }

    /* 触发扫描并取结果 */
    snprintf(cmd, sizeof(cmd), "%s -i %s scan 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE);
    net_shell_run(cmd);
    usleep(1500 * 1000); /* 等待扫描结果 */

    snprintf(cmd, sizeof(cmd), "%s -i %s scan_results 2>/dev/null", WPA_CLI, WPA_CTRL_IFACE);
    if (net_shell_cmd(cmd, out, sizeof(out)) != 0)
    {
        return -1;
    }

    /* 多行解析 scan_results：逐行取 bssid/freq/signal/flags/ssid（跳过表头） */
    {
        char *line = out;
        int first = 1;
        while (line != NULL && *line != '\0' && count < max_cnt)
        {
            char *nl = strchr(line, '\n');
            char bssid[18] = {0}, flags[64] = {0}, ssid[33] = {0};
            int freq = 0, signal = 0;

            if (nl != NULL)
            {
                *nl = '\0';
            }
            if (first) /* 跳过表头 */
            {
                first = 0;
            }
            else if (sscanf(line, "%17s %d %d %63s %32[^\n]", bssid, &freq, &signal, flags, ssid) >= 4)
            {
                snprintf(aps[count].mac, sizeof(aps[count].mac), "%s", bssid);
                aps[count].signal = signal;
                aps[count].security = (strstr(flags, "WPA") != NULL) ? 1 : (strstr(flags, "WEP") != NULL) ? 2 : 0;
                snprintf(aps[count].ssid, sizeof(aps[count].ssid), "%s", ssid);
                count++;
            }
            line = (nl != NULL) ? nl + 1 : NULL;
        }
    }

    net_publish(EVENTHUB_EV_WIFI_SCAN_DONE, (int32_t)count, 0);
    return count;
}

int net_wifi_get_status(net_wifi_status_t *st)
{
    if (st == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(&g_wifi_lock);
    memset(st, 0, sizeof(*st));
    st->mode = g_mode;
    st->connected = g_connected;
    snprintf(st->ssid, sizeof(st->ssid), "%s", g_cur_ssid);
    snprintf(st->ip, sizeof(st->ip), "%s", g_cur_ip);
    st->rssi = g_cur_rssi;
    pthread_mutex_unlock(&g_wifi_lock);
    return 0;
}

/* ==================== 用户 AP 开关 / 休眠唤醒（状态机对接） ==================== */

int net_wifi_set_ap_switch(int on)
{
    on = on ? 1 : 0;
    wifi_param_set_str(WIFI_KEY_AP_SWITCH, on ? "1" : "0");
    NET_LOG_I("ap_switch -> %d", on);
    /* 用户开关即刻生效：开=起 AP，关=关 AP */
    return net_wifi_set_mode(on ? NET_WIFI_MODE_AP : NET_WIFI_MODE_NONE);
}

int net_wifi_get_ap_switch(void)
{
    return wifi_param_get_int(WIFI_KEY_AP_SWITCH, 0) ? 1 : 0;
}

int net_wifi_sleep(void)
{
    /* 休眠：关 WiFi */
    NET_LOG_I("wifi sleep -> OFF");
    return net_wifi_set_mode(NET_WIFI_MODE_NONE);
}

int net_wifi_wake(void)
{
    int ap_switch = net_wifi_get_ap_switch();

    NET_LOG_I("wifi wake, ap_switch=%d", ap_switch);

    /* 唤醒后按用户开关恢复：开则起 AP，否则保持关闭 */
    return net_wifi_set_mode(ap_switch ? NET_WIFI_MODE_AP : NET_WIFI_MODE_NONE);
}

/* ============================ 生命周期（net_api.c 编排） ============================ */

int net_wifi_init(void)
{
    pthread_mutex_lock(&g_wifi_lock);
    g_mode = NET_WIFI_MODE_NONE;
    g_connected = 0;
    pthread_mutex_unlock(&g_wifi_lock);

    if (g_run == 0)
    {
        int ret = pthread_create(&g_tid, NULL, monitor_thread, NULL);
        if (ret != 0)
        {
            NET_LOG_E("create monitor thread failed: %d", ret);
            g_run = 0;
            return -1;
        }
        pthread_detach(g_tid);
        g_run = 1;
    }

    /* 产测模式默认走 STA：从 SD 配网文件读账号密码连接（否则启动默认关 WiFi） */
    if (IsProductMode())
    {
        if (net_wifi_protest_connect() != 0)
        {
            NET_LOG_W("product-test STA connect fail (keep wifi off)");
        }
    }

    NET_LOG_I("net_wifi_init done, default OFF (mode=%d)", net_wifi_get_mode());
    return 0;
}

void net_wifi_uninit(void)
{
    if (g_run)
    {
        /* detach 线程，等待自然退出（周期 2s 内退出） */
        usleep(2100 * 1000);
        g_run = 0;
        return;
    }

    net_wifi_set_mode(NET_WIFI_MODE_NONE);
    NET_LOG_I("net_wifi_uninit done");
}