/**
 * @file    net_internal.h
 * @brief   网络模块内部共享（net_api 与各子模块 net_wifi / net_bt / net_eth 之间使用）
 *
 * 仅 NET 模块内部 .c 之间互相包含用；业务侧禁止 include 本头（对外只认 net_api.h）。
 *
 * 说明：net_wifi_* / net_bt_* / net_eth_* 为子模块内部实现接口，由 net_api.c 的
 *      net_* 门面转发；对外统一走 net_api.h，不暴露子模块命名与子头。
 */

#ifndef __NET_INTERNAL_H__
#define __NET_INTERNAL_H__

#include <stdint.h>
#include <stdbool.h>

#include "LogManager.h"
#include "global_macro.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "net_api.h" /* 公共类型 */

#ifdef __cplusplus
extern "C"
{
#endif

/* 模块日志：网络统一走 NET 模块日志开关，便于集中过滤 */
#define NET_LOG_E(format...) LOG_E(LOG_MODULE_NET, format)
#define NET_LOG_W(format...) LOG_W(LOG_MODULE_NET, format)
#define NET_LOG_I(format...) LOG_I(LOG_MODULE_NET, format)
#define NET_LOG_D(format...) LOG_D(LOG_MODULE_NET, format)

/** 执行 shell 命令并取回输出（去尾部换行）。返回 0 成功，-1 失败。
 *  内部用 ShellCmdOut，禁止在事件回调/状态机里长耗时调用。 */
int net_shell_cmd(const char *cmd, char *out, int out_size);

/** 仅执行命令不取输出。返回 shell 退出码（-1 执行失败） */
int net_shell_run(const char *cmd);

/** 投递无负载网络事件（封装 eventhub，避免各子模块重复样板） */
void net_publish(eventhub_event_id_t event_id, int32_t arg1, int32_t arg2);

/** 投递带字符串负载的网络事件 */
void net_publish_str(eventhub_event_id_t event_id, int32_t arg1, const char *str);

/* ============================ WiFi 子模块内部接口（net_wifi.c） ============================ */
/* 生命周期（由 net_api.c 编排，业务不直接调用） */
int net_wifi_init(void);
void net_wifi_uninit(void);
int net_wifi_sleep(void); /* 休眠：关 WiFi */
int net_wifi_wake(void);  /* 唤醒：按 ap_switch 恢复 */

/* 功能实现（由 net_api.c 的 net_* 门面转发；net_wifi/net_bt 子模块间亦直接调用） */
net_wifi_mode_e net_wifi_get_mode(void);
int net_wifi_set_mode(net_wifi_mode_e mode);
int net_wifi_sta_connect(const char *ssid, const char *passwd);
int net_wifi_sta_disconnect(void);
int net_wifi_scan(net_wifi_ap_t *aps, int max_cnt);
int net_wifi_get_status(net_wifi_status_t *st);
int net_wifi_set_ap_switch(int on);
int net_wifi_get_ap_switch(void);

/** 链路状态变化后置脏，路由检查线程收敛并更新系统路由（net_wifi/net_eth 调用） */
void net_notify_link_changed(void);

/* ============================ 有线子模块生命周期（net_eth.c，仅产测） ============================ */
#ifdef __SUPPORT_ETH_WIRED__
int net_eth_init(void);
void net_eth_uninit(void);
#endif

#ifdef __cplusplus
}
#endif
#endif /* __NET_INTERNAL_H__ */
