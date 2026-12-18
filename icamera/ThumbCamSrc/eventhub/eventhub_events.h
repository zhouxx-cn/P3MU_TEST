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
 *     0x08 USH      用户意图（UI Session，UI → HSM 单向业务语义事件）
 *     0x14 SDKHI    海思 SDK 组件域（recordmng/storagemng/filemng 原生事件；
 *                   ID 由 SDK OT_APPCOMM_EVENTID_BASE=0x10000000 |
 *                   (OT_SUBSYSTEM_REF=4)<<20 组合，实测值域 0x14xxxxxx，
 *                   与业务域天然不冲突，业务侧直接引用 SDK 组件头文件中的事件枚举订阅）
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
#define EVENTHUB_MODULE_USH     (0x08)
#define EVENTHUB_MODULE_SDKHI   (0x14) /* 海思 SDK 组件域（透传，不做业务拆分；仅文档用途，
                                        * SDK 事件 ID 直接引用 SDK 头文件枚举，不经本宏组合） */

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
/** 系统状态发生变化（payload = 目标状态名字符串，含结尾 '\0'，见 thumcam_hsm.h） */
#define EVENTHUB_EV_SYS_STATE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x000A)
/** 工作模式变化（arg1 = EVENTHUB_WORK_MODE_*，由状态机发布） */
#define EVENTHUB_EV_SYS_MODE_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x000B)
/** 配置项变化（arg1 = EVENTHUB_CFG_ID_*，arg2 = 新值，由状态机发布） */
#define EVENTHUB_EV_SYS_CFG_CHANGED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x000C)
/** 意图被状态机拒绝（arg1 = 被拒绝的 USH 事件 ID，payload = 原因字符串） */
#define EVENTHUB_EV_SYS_OP_REJECTED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_SYS, 0x000D)

/* ============================ 物理按键 ============================ */
/** 按键按下（arg1 = 按键码，见 EVENTHUB_KEY_*；arg2 = 0 短按 / 1 长按） */
#define EVENTHUB_EV_KEY_PRESSED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_KEY, 0x0001)
/** 按键释放（arg1 = 按键码） */
#define EVENTHUB_EV_KEY_RELEASED EVENTHUB_EVENT_ID(EVENTHUB_MODULE_KEY, 0x0002)

/* 按键码（3 键样机 + 预留电源键；与 UI 的 ui_key_code_t 数值对齐） */
#define EVENTHUB_KEY_UP    (0) /* 上：焦点上移 / 切模式 */
#define EVENTHUB_KEY_DOWN  (1) /* 下：焦点下移 / 切模式 */
#define EVENTHUB_KEY_OK    (2) /* 确认：快门 / 进入 */
#define EVENTHUB_KEY_POWER (3) /* 电源键（预留）：短按亮熄屏 / 长按关机 */

/* 工作模式（USH_MODE_SELECT arg1 / SYS_MODE_CHANGED arg1；
 * 与 UI 的 ui_work_mode_t、状态机的 thumcam_work_mode_e 数值严格对齐） */
#define EVENTHUB_WORK_MODE_RECORD    (0)
#define EVENTHUB_WORK_MODE_PHOTO     (1)
#define EVENTHUB_WORK_MODE_TIMELAPSE (2)
#define EVENTHUB_WORK_MODE_SLOW      (3)
#define EVENTHUB_WORK_MODE_PLAYBACK  (4)
#define EVENTHUB_WORK_MODE_SETTING   (5)

/* USB 工作模式（USH_USB_MODE_SELECT arg1） */
#define EVENTHUB_USB_MODE_CHG_ONLY    (0)
#define EVENTHUB_USB_MODE_UVC         (1)
#define EVENTHUB_USB_MODE_MASS_STORAGE (2)

/* 配置项 ID（USH_CFG_UPDATE arg1 / SYS_CFG_CHANGED arg1；与设置页字段对齐） */
#define EVENTHUB_CFG_RESOLUTION    (0) /* 0=2304x1296 1=1080P 2=720P */
#define EVENTHUB_CFG_LOOP_RECORD   (1) /* 0/1 */
#define EVENTHUB_CFG_WDR           (2) /* 0/1 */
#define EVENTHUB_CFG_FLIP          (3) /* 0 关 / 1 垂直翻转 / 2 水平翻转 / 3 180 */
#define EVENTHUB_CFG_IR_NIGHT      (4) /* 0 自动 / 1 常开 / 2 关 */
#define EVENTHUB_CFG_AUDIO         (5) /* 0/1 */
#define EVENTHUB_CFG_WATERMARK     (6) /* 0/1 */
#define EVENTHUB_CFG_WIFI_ON       (7) /* 0/1 */
#define EVENTHUB_CFG_LANGUAGE      (8) /* 0..语言数-1，与 ui_lang_id_t 对齐 */
#define EVENTHUB_CFG_SAVER_TIMEOUT (9) /* 屏保超时秒数，0 关闭 */
#define EVENTHUB_CFG_AUTO_POWEROFF (10) /* 自动关机超时秒数，0 关闭 */
#define EVENTHUB_CFG_ID_MAX        (11)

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

/* ============================ 用户意图（USH，UI → HSM 单向） ============================
 * UI 消费按键/触摸后翻译成业务语义发布到本域；状态机是唯一订阅裁决方。
 * UI 不做业务决策：发布后等待状态机以 SYS_MODE_CHANGED / SYS_STATE_CHANGED /
 * SYS_OP_REJECTED 回执驱动界面刷新。
 */
/** 切换工作模式（arg1 = EVENTHUB_WORK_MODE_*） */
#define EVENTHUB_EV_USH_MODE_SELECT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0001)
/** 页面返回（arg1 = 恢复的拍摄模式 EVENTHUB_WORK_MODE_*，回放/设置页退出用） */
#define EVENTHUB_EV_USH_PAGE_BACK EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0004)
/** 开始录像（arg1 = 录像子模式：EVENTHUB_REC_MODE_*，统一入口） */
#define EVENTHUB_EV_USH_REC_START EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x000B)
/** 停止录像 */
#define EVENTHUB_EV_USH_REC_STOP EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x000C)
/** 拍照单拍 */
#define EVENTHUB_EV_USH_PHOTO_SNAP EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x000D)
/** 倒计时拍照（arg1 = 秒，0 表示用已配置值） */
#define EVENTHUB_EV_USH_PHOTO_DELAY EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x000E)
/** 取消倒计时拍照 */
#define EVENTHUB_EV_USH_PHOTO_DELAY_CANCEL EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x000F)
/** 回放上一个文件 */
#define EVENTHUB_EV_USH_PB_PREV EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0015)
/** 回放下一个文件 */
#define EVENTHUB_EV_USH_PB_NEXT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0016)
/** 回放删除文件（arg1 = 文件序号） */
#define EVENTHUB_EV_USH_PB_DELETE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0019)
/** USB 模式选择（arg1 = EVENTHUB_USB_MODE_*，USB 弹窗确认后发布） */
#define EVENTHUB_EV_USH_USB_MODE_SELECT EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0029)
/** 配置更新（arg1 = EVENTHUB_CFG_ID_*，arg2 = 新值；全部配置类意图合并为此一条） */
#define EVENTHUB_EV_USH_CFG_UPDATE EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0050)
/** 用户活动（不产生业务动作的交互，仅重置屏保/休眠/自动关机计时） */
#define EVENTHUB_EV_USH_USER_ACTIVITY EVENTHUB_EVENT_ID(EVENTHUB_MODULE_USH, 0x0047)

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

/* ============================ 海思 SDK 组件域（recordmng / storagemng / filemng） ============================ */
/* 以下 EVENTHUB_EV_* 与 SDK 头文件 ot_appcomm_define.h / ss_recordmng.h /
 * ss_storagemng.h / ot_filemng_comm.h 中的 OT_EVENT_* 数值逐项相等：
 *   base = OT_APPCOMM_EVENTID_BASE (0x10000000)
 *   subsystem = OT_SUBSYSTEM_REF (4)  => 0x00400000
 *   值 = 0x10400000 | (module << 12) | index
 * 订阅方可继续使用 OT_EVENT_*，也可迁移为 EVENTHUB_EV_*。 */

/* recordmng（module = 0x02） */
#define EVENTHUB_EV_RECMNG_FILE_BEGIN          (0x10402000u)
#define EVENTHUB_EV_RECMNG_FILE_END            (0x10402001u)
#define EVENTHUB_EV_RECMNG_MANUAL_SPLIT_FILE_END (0x10402002u)
#define EVENTHUB_EV_RECMNG_ERROR               (0x10402003u)
#define EVENTHUB_EV_RECMNG_MUXER_CNT_CHANGE    (0x10402004u)
#define EVENTHUB_EV_RECMNG_TASK_START          (0x10402005u)
#define EVENTHUB_EV_RECMNG_TASK_STOP           (0x10402006u)
#define EVENTHUB_EV_RECMNG_TASK_AUTO_STOP      (0x10402007u)

/* storagemng（module = 0x30） */
#define EVENTHUB_EV_STORAGEMNG_DEV_UNPLUGED    (0x10430000u)
#define EVENTHUB_EV_STORAGEMNG_DEV_CONNECTING  (0x10430001u)
#define EVENTHUB_EV_STORAGEMNG_DEV_ERROR       (0x10430002u)
#define EVENTHUB_EV_STORAGEMNG_DEV_CONNECT_FAILED (0x10430003u)
#define EVENTHUB_EV_STORAGEMNG_FS_CHECKING     (0x10430004u)
#define EVENTHUB_EV_STORAGEMNG_FS_CHECK_FAILED (0x10430005u)
#define EVENTHUB_EV_STORAGEMNG_FS_EXCEPTION    (0x10430006u)
#define EVENTHUB_EV_STORAGEMNG_MOUNTED         (0x10430007u)
#define EVENTHUB_EV_STORAGEMNG_MOUNT_FAILED    (0x10430008u)

/* filemng（module = 0x04） */
#define EVENTHUB_EV_FILEMNG_SCAN_COMPLETED     (0x10404000u)
#define EVENTHUB_EV_FILEMNG_SCAN_FAIL          (0x10404001u)
#define EVENTHUB_EV_FILEMNG_SPACE_FULL         (0x10404002u)
#define EVENTHUB_EV_FILEMNG_SPACE_ENOUGH       (0x10404003u)
#define EVENTHUB_EV_FILEMNG_REPAIR_BEGIN       (0x10404004u)
#define EVENTHUB_EV_FILEMNG_REPAIR_END         (0x10404005u)
#define EVENTHUB_EV_FILEMNG_REPAIR_FAILED      (0x10404006u)
#define EVENTHUB_EV_FILEMNG_UNIDENTIFICATION   (0x10404007u)

#ifdef __cplusplus
}
#endif

#endif /* __EVENTHUB_EVENTS_H__ */
