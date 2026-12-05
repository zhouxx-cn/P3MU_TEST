/**
 * @file    eventhub_events.h
 * @brief   拇指相机常用事件定义（事件 ID + 负载结构）
 *
 * 事件 ID 编码规则（见 eventhub.h 的 EVENTHUB_EVENT_ID 宏）：
 *   高 8 位 = 模块号，低 24 位 = 模块内序号
 *
 *   模块号分配（各模块只在自己的号段内定义事件，互不冲突）：
 *     0x01 SYS      系统 / 电源 / 休眠
 *     0x02 KEY      物理按键
 *     0x03 MEDIA    录像 / 拍照 / 回放
 *     0x04 STORAGE  SD 卡 / 文件
 *     0x05 NET      WiFi / APP 远程
 *     0x06 UI       界面
 *     0x07 DEVICE   电池 / 温度 / USB 等外设
 *
 * 负载约定：
 *   - 无负载的事件，参数一律放在 arg1 / arg2；
 *   - 有负载的事件，用 eventhub_event_set_payload() 写入，
 *     负载结构体定义在下方，使用时按指针取出（见 eventhub_event_get_payload）。
 */

#ifndef __EVENTHUB_EVENTS_H__
#define __EVENTHUB_EVENTS_H__

#include "eventhub.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ============================ 模块号 ============================ */
#define EVENTHUB_MODULE_SYS     (0x01)
#define EVENTHUB_MODULE_KEY     (0x02)
#define EVENTHUB_MODULE_MEDIA   (0x03)
#define EVENTHUB_MODULE_STORAGE (0x04)
#define EVENTHUB_MODULE_NET     (0x05)
#define EVENTHUB_MODULE_UI      (0x06)
#define EVENTHUB_MODULE_DEVICE  (0x07)

/* ============================ 系统 / 电源 ============================ */
/** 上电启动（arg1 = 启动原因：0 上电 / 1 电源键开机） */
#define EVENTHUB_EV_SYS_POWER_ON EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0001)
/** 关机（arg1 = 关机原因） */
#define EVENTHUB_EV_SYS_POWER_OFF EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0002)
/** 进入休眠 */
#define EVENTHUB_EV_SYS_SLEEP_ENTER EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0003)
/** 退出休眠 */
#define EVENTHUB_EV_SYS_SLEEP_EXIT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0004)
/** 进入屏保 */
#define EVENTHUB_EV_SYS_SCREENSAVER_ENTER EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0005)
/** 退出屏保 */
#define EVENTHUB_EV_SYS_SCREENSAVER_EXIT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0006)
/** 自动关机 */
#define EVENTHUB_EV_SYS_AUTO_POWEROFF EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0007)
/** 低电告警（arg1 = 电量百分比） */
#define EVENTHUB_EV_SYS_BATTERY_LOW EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0008)
/** 过温告警（arg1 = 温度值，单位摄氏度） */
#define EVENTHUB_EV_SYS_OVER_TEMP EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x0009)
/** 系统状态发生变化（arg1 = 状态机当前状态名哈希外的序号，见 thumcam_hsm.h） */
#define EVENTHUB_EV_SYS_STATE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x000A)

/* ============================ 物理按键 ============================ */
/** 按键按下（arg1 = 按键码，见 EVENTHUB_KEY_*；arg2 = 0 短按 / 1 长按） */
#define EVENTHUB_EV_KEY_PRESSED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_KEY, 0x0001)
/** 按键释放（arg1 = 按键码） */
#define EVENTHUB_EV_KEY_RELEASED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_KEY, 0x0002)

/* 按键码 */
#define EVENTHUB_KEY_POWER    (0) /* 电源键 */
#define EVENTHUB_KEY_RECORD   (1) /* 录像键 */
#define EVENTHUB_KEY_PHOTO    (2) /* 拍照键 */
#define EVENTHUB_KEY_PLAYBACK (3) /* 回放键 */
#define EVENTHUB_KEY_SETTING  (4) /* 设置键 */
#define EVENTHUB_KEY_MODE     (5) /* 模式键 */

/* ============================ 媒体 ============================ */
/** 开始录像（arg1 = 录像模式：0 普通 / 1 延时 / 2 慢动作） */
#define EVENTHUB_EV_MEDIA_REC_START EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0001)
/** 停止录像（arg1 = 停止原因） */
#define EVENTHUB_EV_MEDIA_REC_STOP EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0002)
/** 录像分片完成，负载为 file_info_t */
#define EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0003)
/** 拍照完成，负载为 file_info_t */
#define EVENTHUB_EV_MEDIA_PHOTO_DONE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0004)
/** 媒体错误（arg1 = 错误码） */
#define EVENTHUB_EV_MEDIA_ERROR EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0005)
/** 回放开始（arg1 = 文件序号） */
#define EVENTHUB_EV_MEDIA_PLAYBACK_START EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0006)
/** 回放结束 */
#define EVENTHUB_EV_MEDIA_PLAYBACK_STOP EVENTHUB_EVENT_ID(EVENTHUB_MODULE_MEDIA, 0x0007)

/* 录像模式 */
#define EVENTHUB_REC_MODE_NORMAL    (0)
#define EVENTHUB_REC_MODE_TIMELAPSE (1)
#define EVENTHUB_REC_MODE_SLOW      (2)

/** 文件信息负载（用于 REC_SEGMENT_DONE / PHOTO_DONE） */
typedef struct
{
    char path[256];        /* 文件完整路径 */
    uint32_t size;         /* 文件大小（字节） */
    uint64_t duration_ms;  /* 时长（毫秒），照片为 0 */
    uint32_t index;        /* 文件序号 */
} eventhub_file_info_t;

/* ============================ 存储 ============================ */
/** SD 卡插入 */
#define EVENTHUB_EV_SD_INSERT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_STORAGE, 0x0001)
/** SD 卡拔出 */
#define EVENTHUB_EV_SD_REMOVE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_STORAGE, 0x0002)
/** SD 卡写满（arg1 = 已用百分比） */
#define EVENTHUB_EV_SD_FULL EVENTHUB_EVENT_ID(EVENTHUB_MODULE_STORAGE, 0x0003)
/** SD 卡错误（arg1 = 错误码） */
#define EVENTHUB_EV_SD_ERROR EVENTHUB_EVENT_ID(EVENTHUB_MODULE_STORAGE, 0x0004)
/** 文件列表变化（arg1 = 变化类型：0 新增 / 1 删除） */
#define EVENTHUB_EV_FILE_LIST_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_STORAGE, 0x0005)

/* ============================ 网络 / APP ============================ */
/** WiFi 已连接（负载为 ssid 字符串，可为 NULL） */
#define EVENTHUB_EV_WIFI_CONNECTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0001)
/** WiFi 已断开 */
#define EVENTHUB_EV_WIFI_DISCONNECTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0002)
/** APP 已连接 */
#define EVENTHUB_EV_APP_CONNECTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0003)
/** APP 已断开 */
#define EVENTHUB_EV_APP_DISCONNECTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0004)
/** 收到 APP 指令（arg1 = 指令码，负载为指令参数） */
#define EVENTHUB_EV_APP_COMMAND EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0005)
/** WiFi 扫描完成（arg1 = 扫描到的 AP 数量） */
#define EVENTHUB_EV_WIFI_SCAN_DONE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0006)
/** WiFi 模式变化（arg1 = net_wifi_mode_e：0 关 / 1 STA / 2 AP） */
#define EVENTHUB_EV_WIFI_MODE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0007)
/** WiFi AP 已启动就绪 */
#define EVENTHUB_EV_WIFI_AP_STARTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0008)
/** WiFi AP 已停止 */
#define EVENTHUB_EV_WIFI_AP_STOPPED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x0009)
/** WiFi 连接失败（arg1 = 失败原因码） */
#define EVENTHUB_EV_WIFI_CONNECT_FAIL EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x000A)
/** 网络 IP 变化（负载为新 IP 字符串，DHCP/静态变化均触发） */
#define EVENTHUB_EV_NET_IP_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x000B)
/** 当前网络通道类型变化（arg1 = net_type_e：0 无 / 1 WiFi / 2 有线） */
#define EVENTHUB_EV_NET_TYPE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x000C)
/** 蓝牙状态变化（arg1 = net_bt_status_e） */
#define EVENTHUB_EV_BT_STATE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x000D)
/** 蓝牙收到 App 配网数据（arg1 = 子命令 key_id，负载为数据） */
#define EVENTHUB_EV_BT_RECV_DATA EVENTHUB_EVENT_ID(EVENTHUB_MODULE_NET, 0x000E)

/* ============================ 界面 ============================ */
/** 界面刷新请求（arg1 = 页面 ID） */
#define EVENTHUB_EV_UI_REFRESH EVENTHUB_EVENT_ID(EVENTHUB_MODULE_UI, 0x0001)
/** 界面提示（负载为提示文本） */
#define EVENTHUB_EV_UI_TOAST EVENTHUB_EVENT_ID(EVENTHUB_MODULE_UI, 0x0002)

/* ============================ 外设 ============================ */
/** USB 插入 */
#define EVENTHUB_EV_USB_INSERT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0001)
/** USB 拔出 */
#define EVENTHUB_EV_USB_REMOVE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0002)
/** USB 模式变化（arg1 = 模式：0 仅充电 / 1 UVC / 2 存储） */
#define EVENTHUB_EV_USB_MODE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0003)
/** 电量变化（arg1 = 电量百分比） */
#define EVENTHUB_EV_BATTERY_LEVEL EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0004)
/** 温度变化（arg1 = 温度值，单位摄氏度） */
#define EVENTHUB_EV_TEMPERATURE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0005)
/** 有线链路状态变化（仅产测版本使用：arg1 = 0 断开 / 1 连接） */
#define EVENTHUB_EV_ETH_LINK_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_DEVICE, 0x0006)

#ifdef __cplusplus
}
#endif

#endif /* __EVENTHUB_EVENTS_H__ */
