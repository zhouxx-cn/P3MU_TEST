/**
 * @file    net_api.h
 * @brief   网络模块统一对外接口（唯一对外头）
 *
 * 设计原则：
 *   - 业务侧只允许 include 本头文件；net_api 内部统一管理 WiFi / 有线 / 蓝牙三个通道，
 *     各子通道（net_wifi / net_eth / net_bt）的实现细节与内部接口对其余模块不可见；
 *   - 对外一律是 net_* 门面函数，由 net_api.c 统一编排/转发到内部子模块；
 *   - 网络事件不直接回调业务，经 eventhub 抛出，由 HSM 状态机自管理订阅者
 *   - 配置只读写 Param，不自建配置文件。
 *
 * 通道仲裁：net_get_cur_type() 返回当前联网通道（有线优先，其次 WiFi）。
 */

#ifndef __NET_API_H__
#define __NET_API_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* ==================================================================================
 * 公共类型
 * ================================================================================== */

/** 当前网络通道类型（由 net_get_cur_type 仲裁） */
typedef enum
{
    NET_TYPE_NONE = 0,
    NET_TYPE_WIFI, /* WiFi STA 已连接 */
    NET_TYPE_ETH,  /* 有线已连接（仅产测） */
} net_type_e;

/** WiFi 工作模式 */
typedef enum
{
    NET_WIFI_MODE_NONE = 0, /* 关闭 */
    NET_WIFI_MODE_STA,      /* 站点（连路由器） */
    NET_WIFI_MODE_AP,       /* 热点（供 APP 直连） */
} net_wifi_mode_e;

/** AP 模式固定 SSID/密码（固件固化，UI 不可改） */
#define NET_WIFI_AP_SSID "ThumbCam-XXXX" /* 量产前统一替换，XXXX=SN 后缀可由产测写入 */
#define NET_WIFI_AP_PASSWD "12345678"

/** 扫描到的 WiFi 热点 */
typedef struct
{
    char ssid[33]; /* SSID（含结尾 \0） */
    char mac[18];  /* AP MAC "xx:xx:xx:xx:xx:xx" */
    int signal;    /* 信号强度 dBm */
    int security;  /* 0 开放 / 1 WPA / 2 WEP */
} net_wifi_ap_t;

/** WiFi 状态 */
typedef struct
{
    net_wifi_mode_e mode;
    int connected;         /* STA 是否已连上 0/1 */
    char ssid[33];         /* 当前 SSID */
    char ip[16];           /* STA 获取到的 IP，未连接为空串 */
    int rssi;              /* STA 信号 */
    net_wifi_ap_t ap_info; /* AP 模式：自身热点信息 */
} net_wifi_status_t;

/** 蓝牙工作模式 */
typedef enum
{
    NET_BT_MODE_GENERAL = 0, /* 通用：可被 APP 发现/连接（AIC 配网） */
    NET_BT_MODE_PROTEST,     /* 产测 */
} net_bt_mode_e;

/** 蓝牙状态 */
typedef enum
{
    NET_BT_STATUS_OFF = 0,
    NET_BT_STATUS_ON,
    NET_BT_STATUS_CONNECTED,
} net_bt_status_e;

/** 蓝牙状态信息 */
typedef struct
{
    net_bt_mode_e mode; /* 当前工作模式 */
    net_bt_status_e status;
    char name[32]; /* 本机蓝牙名 */
} net_bt_status_t;

/** 有线状态（仅产测） */
typedef struct
{
    int link;  /* 链路 0/1 */
    int speed; /* 速率 Mbps */
    char ip[16];
    char mac[18];
} net_eth_status_t;

/* ==================================================================================
 * 生命周期（net_api.c）
 * ================================================================================== */

/**
 * @brief  初始化网络模块（WiFi + 有线），创建监听线程
 *         启动默认关 WiFi；产测模式读 PRODUCTTEST_WIFI_FILE 走 STA
 * @return 0 成功，-1 失败
 */
int net_init(void);

/** 反初始化：停线程、关 WiFi、清理（不影响用户开关持久状态） */
void net_uninit(void);

/** 获取当前网络通道类型 */
net_type_e net_get_cur_type(void);

/**
 * @brief  获取当前可用 IP
 * @param  ip_buf  输出缓冲
 * @param  out_size 缓冲大小
 * @return 0 成功，-1 无 IP 或参数错误
 */
int net_get_ip_addr(char *ip_buf, int out_size);

/** 状态机休眠态切入：关 WiFi + 蓝牙 */
int net_on_sleep(void);

/** 状态机休眠态退出：按用户 AP 开关恢复 WiFi(AP) */
int net_on_wake(void);

/**
 * @brief  调试接口：打印当前网络状态总览（通道/IP/WiFi/AP 开关/蓝牙/有线）
 *         供 RShell "netinfo" 指令输出
 */
void net_debug_dump(void);

/* ==================================================================================
 * WiFi 门面（net_api.c 转发到内部 net_wifi_*）
 * ================================================================================== */

net_wifi_mode_e net_get_wifi_mode(void);                   /* 获取 WiFi 模式 */
int net_sta_connect(const char *ssid, const char *passwd); /* STA 连接 */
int net_sta_disconnect(void);                              /* STA 断开 */
int net_scan(net_wifi_ap_t *aps, int max_cnt);             /* 扫描周围热点 */
int net_get_wifi_status(net_wifi_status_t *st);            /* 获取 WiFi 状态 */
int net_set_ap_switch(int on);                             /* 用户 AP 开关（持久） */
int net_get_ap_switch(void);                               /* 读 AP 开关 */

/* ==================================================================================
 * 蓝牙门面（net_bt.c）
 * ================================================================================== */

/**
 * @brief  开启蓝牙，进入指定模式（AIC：ble_send 内守护自动起 lbh_server）
 * @return 0 成功，-1 失败
 */
int net_bt_start(net_bt_mode_e mode);

/** 关闭蓝牙（不影响持久用户开关） */
int net_bt_stop(void);

/** 蓝牙是否开启（0/1） */
int net_bt_is_open(void);

/** 获取蓝牙状态 */
int net_bt_get_status(net_bt_status_t *st);

/* ==================================================================================
 * 有线门面（net_eth.c，仅产测编译）
 * ================================================================================== */

#ifdef __SUPPORT_ETH_WIRED__
int net_eth_up(void);                         /* 拉有线网口（ifconfig up） */
int net_eth_down(void);                       /* 停有线网口 */
int net_eth_get_status(net_eth_status_t *st); /* 获取有线状态 */
#endif

#ifdef __cplusplus
}
#endif
#endif /* __NET_API_H__ */
