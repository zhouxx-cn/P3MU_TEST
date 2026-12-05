/**
 * @file    net_bt.c
 * @brief   AIC8800D80 蓝牙真实对接（参考 IPC __SUPPORT_AIC_BLUETOOTH__）
 *
 * 分层：
 *   - 驱动层 atbm_nimble_api：BluetoothOpen/BluetoothSendData/BluetoothClose，
 *     依赖设备侧守护进程 lbh_server（/usr/sbin/lbh_server + ble_userconfig.json）。
 *   - 协议层 XRSBLE_L1/L2：App 配网协议，L2 解析 WiFi SSID/密码/时区后回调本模块，
 *     本模块据此调 net_wifi_sta_connect 完成 STA 连接，并投递 eventhub 事件。
 *
 * 约束：
 *   - XRSBLE_L2 收包回调内禁止调用 XRSBLE 协议库接口（会死锁），需回包时走发送线程。
 *   - 蓝牙只做网络/配网动作 + 投递 eventhub 事件，不直接调用业务层。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdint.h>

#include "net_api.h"
#include "net_internal.h"
#include "eventhub_events.h"

#include "atbm_nimble_api.h" /* AIC 驱动：Bluetooth* */
#include "XRSBLE_L1.h"       /* XRSBLE L1：XRSBLE_L1_RecvProcess */
#include "XRSBLE_L2.h"       /* XRSBLE L2：App 配网协议 */

/* lbh_server 守护进程与配置（对齐 IPC loadBlueToothServer） */
#define LBH_SERVER_CMD "lbh_server -p /usr/sbin/ble_userconfig.json -s ble usb &"
#define LBH_SERVER_KILL "killall -9 lbh_server >/dev/null 2>&1"

/* 蓝牙广播名前缀（≤25 字节，含 UID 后缀） */
#define BT_NAME_PREFIX "P3MU-CAM"

#define BT_PARAM_SECTION "bt"
#define BT_KEY_NAME "name"

static pthread_mutex_t g_bt_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_bt_inited = 0; /* 蓝牙已打开 */
static net_bt_mode_e g_bt_mode = NET_BT_MODE_GENERAL;
static net_bt_status_e g_bt_status = NET_BT_STATUS_OFF;
static char g_bt_name[32] = {0};

/* 配网缓存（SSID/密码/时区 收齐后触发 STA 连接） */
static char g_cfg_ssid[33] = {0};
static char g_cfg_pwd[65] = {0};
static int g_cfg_tz = 0;
static int g_cfg_got_ssid = 0;
static int g_cfg_got_pwd = 0;

/* ============================ base64 解码（App 配网字段为 base64） ============================ */
static int bt_base64_decode(const char *in, char *out, int out_size)
{
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int val = 0, valb = -8, n = 0;

    if (in == NULL || out == NULL || out_size <= 0)
    {
        return -1;
    }
    for (; *in != '\0' && *in != '=' && *in != '\r' && *in != '\n'; in++)
    {
        const char *p = strchr(tbl, *in);
        if (p == NULL)
        {
            continue;
        }
        val = (val << 6) + (int)(p - tbl);
        valb += 6;
        if (valb >= 0)
        {
            if (n >= out_size - 1)
            {
                break;
            }
            out[n++] = (char)((val >> valb) & 0xFF);
            valb -= 8;
        }
    }
    out[n] = '\0';
    return n;
}

/* ============================ App 配网收包回调（XRSBLE_L2） ============================ */
static XRSBLE_S32 bt_app_recv_process(XRSBLE_L2CmdData *pCmdData)
{
    if (pCmdData == NULL)
    {
        return -1;
    }
    /* 应答包忽略 */
    if (pCmdData->u8DateType == 1)
    {
        return 0;
    }

    if (pCmdData->u8CmdId == CMD_ID_SET_INFO)
    {
        if (pCmdData->u8KeyId == KEY_ID_WIFI_SSID && pCmdData->pData != NULL)
        {
            XRSBLE_WifiSsidInfo *pSsi = (XRSBLE_WifiSsidInfo *)pCmdData->pData;
            bt_base64_decode(pSsi->szWifiSsidBase64, g_cfg_ssid, sizeof(g_cfg_ssid));
            g_cfg_got_ssid = (g_cfg_ssid[0] != '\0');
            NET_LOG_I("bt cfg ssid=%s", g_cfg_ssid);
        }
        else if (pCmdData->u8KeyId == KEY_ID_WIFI_PWD && pCmdData->pData != NULL)
        {
            XRSBLE_WifiPwdInfo *pPwi = (XRSBLE_WifiPwdInfo *)pCmdData->pData;
            bt_base64_decode(pPwi->szWifiPwdBase64, g_cfg_pwd, sizeof(g_cfg_pwd));
            g_cfg_got_pwd = 1;
            NET_LOG_I("bt cfg pwd got");
        }
        else if (pCmdData->u8KeyId == KEY_ID_TIMEZONE && pCmdData->pData != NULL)
        {
            XRSBLE_TimeZoneInfo *pTzi = (XRSBLE_TimeZoneInfo *)pCmdData->pData;
            g_cfg_tz = pTzi->s16TimeZoneMin;
            NET_LOG_I("bt cfg tz=%d", g_cfg_tz);
        }

        /* 收齐 SSID+密码：触发 STA 连接（时区由业务层按需消费） */
        if (g_cfg_got_ssid && g_cfg_got_pwd)
        {
            NET_LOG_I("bt net-config complete, connect STA");
            net_wifi_sta_connect(g_cfg_ssid, g_cfg_pwd);
            net_publish(EVENTHUB_EV_BT_STATE_CHANGED, (int32_t)NET_BT_STATUS_CONNECTED, (int32_t)g_cfg_tz);
            g_cfg_got_ssid = 0;
            g_cfg_got_pwd = 0;
        }
    }
    else if (pCmdData->u8CmdId == CMD_ID_GET_INFO)
    {
        /* 协议版本 / 5G 查询：需回包时应在回调外线程调 bt_send_proto，避免死锁。
         * 当前按最小实现不主动回包，业务层如需应答可在 bt_app_recv_process 之外处理。 */
        NET_LOG_D("bt GET_INFO key=0x%x (reply via send thread if needed)", pCmdData->u8KeyId);
    }
    return 0;
}

/* ============================ 驱动收包入口（喂 XRSBLE L1） ============================ */
static int bt_drv_recv_cb(unsigned char *pdata, unsigned int nLen)
{
    return XRSBLE_L1_RecvProcess(pdata, nLen);
}

/* ============================ lbh_server 守护进程 ============================ */
static void bt_load_server(void)
{
    char out[128] = {0};
    /* 已在运行则不重复起 */
    if (net_shell_cmd("ps | grep lbh_server | grep -v grep", out, sizeof(out)) == 0 && out[0] != '\0')
    {
        return;
    }
    net_shell_run(LBH_SERVER_CMD);
    usleep(200 * 1000);
}

/* ============================ 对外接口 ============================ */

int net_bt_start(net_bt_mode_e mode)
{
    BluetoothParam bt_param = {0};
    uint8_t mac[6] = {0};

    pthread_mutex_lock(&g_bt_lock);
    if (g_bt_inited)
    {
        pthread_mutex_unlock(&g_bt_lock);
        NET_LOG_W("bt already open");
        return 0;
    }

    /* 广播名：固定前缀（≤25 字节，产品化可改为 param 配置） */
    snprintf(g_bt_name, sizeof(g_bt_name), "%s", BT_NAME_PREFIX);

    bt_load_server();

    /* 广播 MAC：本地管理地址前缀 + 名称派生（实际产品可由模组/param 提供） */
    mac[0] = 0x22;
    mac[1] = 0x33;
    mac[2] = 0x44;
    mac[3] = (uint8_t)g_bt_name[0];
    mac[4] = (uint8_t)g_bt_name[1];
    mac[5] = (uint8_t)g_bt_name[2];

    memset(&bt_param, 0, sizeof(bt_param));
    snprintf(bt_param.szDeviceName, sizeof(bt_param.szDeviceName), "%s", g_bt_name);
    bt_param.pCallbackRecvData = bt_drv_recv_cb;

    if (BluetoothOpen(&bt_param, mac) != 0)
    {
        pthread_mutex_unlock(&g_bt_lock);
        NET_LOG_E("BluetoothOpen failed");
        net_publish(EVENTHUB_EV_BT_STATE_CHANGED, (int32_t)NET_BT_STATUS_OFF, -1);
        return -1;
    }

    /* 协议层：驱动收包 -> XRSBLE_L1 -> L2 -> bt_app_recv_process；发送走 BluetoothSendData */
    {
        XRSBLE_L2InitParam l2 = {0};
        l2.pBleSendDataCallback = (BleSendDataCallback)BluetoothSendData;
        l2.pAppRecvProcessCallback = bt_app_recv_process;
        if (XRSBLE_L2_Init(&l2) != 0)
        {
            NET_LOG_W("XRSBLE_L2_Init failed (raw recv only)");
        }
    }

    g_bt_mode = mode;
    g_bt_status = NET_BT_STATUS_ON;
    g_bt_inited = 1;
    pthread_mutex_unlock(&g_bt_lock);

    net_publish(EVENTHUB_EV_BT_STATE_CHANGED, (int32_t)NET_BT_STATUS_ON, (int32_t)mode);
    NET_LOG_I("bt start ok, name=%s mode=%d", g_bt_name, mode);

    /* 产测模式：蓝牙产测（对端 scan/connect）由业务层按事件驱动，此处仅开启广播 */
    return 0;
}

int net_bt_stop(void)
{
    pthread_mutex_lock(&g_bt_lock);
    if (!g_bt_inited)
    {
        pthread_mutex_unlock(&g_bt_lock);
        return 0;
    }

    XRSBLE_L2_UnInit();
    BluetoothClose();
    net_shell_run(LBH_SERVER_KILL);

    g_bt_status = NET_BT_STATUS_OFF;
    g_bt_inited = 0;
    pthread_mutex_unlock(&g_bt_lock);

    net_publish(EVENTHUB_EV_BT_STATE_CHANGED, (int32_t)NET_BT_STATUS_OFF, 0);
    NET_LOG_I("bt stop ok");
    return 0;
}

int net_bt_is_open(void)
{
    int open;
    pthread_mutex_lock(&g_bt_lock);
    open = g_bt_inited;
    pthread_mutex_unlock(&g_bt_lock);
    return open;
}

int net_bt_get_status(net_bt_status_t *st)
{
    if (st == NULL)
    {
        return -1;
    }
    pthread_mutex_lock(&g_bt_lock);
    st->mode = g_bt_mode;
    st->status = g_bt_status;
    snprintf(st->name, sizeof(st->name), "%s", g_bt_name);
    pthread_mutex_unlock(&g_bt_lock);
    return 0;
}
