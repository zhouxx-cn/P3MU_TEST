/**
 * @file    net_eth.c
 * @brief   有线网口子模块（仅产测版本编译）
 *
 * 量产固件通过 makefile EXCLUDE_SRCS 裁剪本文件。
 * 本文件整体由 __SUPPORT_ETH_WIRED__ 包住（SUPPORT_ETH_WIRED=yes 时定义）。
 */

#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "net_api.h"
#include "net_internal.h"

#ifdef __SUPPORT_ETH_WIRED__

#define ETH_IFACE "eth0"
#define ETH_DHCP "udhcpc"

static pthread_mutex_t g_eth_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_eth_link = 0;
static char g_eth_ip[16] = {0};
static char g_eth_mac[18] = {0};
static int g_eth_speed = 0;

/* 读取 eth0 链路/IP/MAC 状态 */
static void eth_read_status(void)
{
    char out[64] = {0};
    char cmd[128] = {0};

    /* 链路检测：ip link / mii-tool 简化用 carrier */
    snprintf(cmd, sizeof(cmd), "cat /sys/class/net/%s/carrier 2>/dev/null", ETH_IFACE);
    if (net_shell_cmd(cmd, out, sizeof(out)) == 0 && out[0] == '1')
    {
        g_eth_link = 1;
    }
    else
    {
        g_eth_link = 0;
    }

    if (g_eth_link)
    {
        snprintf(cmd, sizeof(cmd), "ifconfig %s 2>/dev/null | grep 'inet addr' | awk '{print $2}' | cut -d: -f2",
                 ETH_IFACE);
        net_shell_cmd(cmd, out, sizeof(out));
        if (out[0] != '\0')
        {
            snprintf(g_eth_ip, sizeof(g_eth_ip), "%s", out);
        }

        snprintf(cmd, sizeof(cmd), "ifconfig %s 2>/dev/null | grep HWaddr | awk '{print $5}'", ETH_IFACE);
        net_shell_cmd(cmd, out, sizeof(out));
        if (out[0] != '\0')
        {
            snprintf(g_eth_mac, sizeof(g_eth_mac), "%s", out);
        }
    }
    else
    {
        g_eth_ip[0] = '\0';
    }
}

int net_eth_up(void)
{
    char cmd[128] = {0};

    snprintf(cmd, sizeof(cmd), "ifconfig %s up", ETH_IFACE);
    if (net_shell_run(cmd) != 0)
    {
        NET_LOG_E("%s up failed", ETH_IFACE);
        return -1;
    }

    /* DHCP 获取 IP */
    snprintf(cmd, sizeof(cmd), "%s -i %s -q &", ETH_DHCP, ETH_IFACE);
    net_shell_run(cmd);

    eth_read_status();
    NET_LOG_I("eth up, link=%d ip=%s", g_eth_link, g_eth_ip);
    net_publish(EVENTHUB_EV_ETH_LINK_CHANGED, (int32_t)g_eth_link, 0);
    net_notify_link_changed();
    return 0;
}

int net_eth_down(void)
{
    char cmd[128] = {0};

    snprintf(cmd, sizeof(cmd), "ifconfig %s down", ETH_IFACE);
    net_shell_run(cmd);

    pthread_mutex_lock(&g_eth_lock);
    g_eth_link = 0;
    g_eth_ip[0] = '\0';
    pthread_mutex_unlock(&g_eth_lock);

    net_publish(EVENTHUB_EV_ETH_LINK_CHANGED, 0, 0);
    net_notify_link_changed();
    return 0;
}

int net_eth_get_status(net_eth_status_t *st)
{
    if (st == NULL)
    {
        return -1;
    }

    pthread_mutex_lock(&g_eth_lock);
    eth_read_status();
    memset(st, 0, sizeof(*st));
    st->link = g_eth_link;
    st->dhcp = 1;
    snprintf(st->ip, sizeof(st->ip), "%s", g_eth_ip);
    snprintf(st->mac, sizeof(st->mac), "%s", g_eth_mac);
    st->speed = g_eth_speed;
    pthread_mutex_unlock(&g_eth_lock);
    return 0;
}

/* ============================ 生命周期（net.c 编排） ============================ */

int net_eth_init(void)
{
    NET_LOG_I("net_eth_init");
    return net_eth_up();
}

void net_eth_uninit(void)
{
    net_eth_down();
    NET_LOG_I("net_eth_uninit done");
}

#endif /* __SUPPORT_ETH_WIRED__ */
