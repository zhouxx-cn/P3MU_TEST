/**
 * @file    eventhub_app.c
 * @brief   事件路由模块对外门面实现：统一初始化入口 + 常用事件注册
 *
 * 全部常用事件的注册集中在本文件，业务侧只调用 eventhub_app_init() 即可，
 * 无需关心事件清单。新增事件时：
 *   1. 在 eventhub_events.h 中定义事件 ID；
 *   2. 在下方的 g_event_table 中补一行 {事件 ID, 事件名}。
 */

#include <stddef.h>

#include "LogManager.h"
#include "eventhub.h"
#include "eventhub_app.h"
#include "eventhub_events.h"

/** 待注册事件清单：{事件 ID, 事件名（仅用于日志）} */
typedef struct
{
    eventhub_event_id_t event_id;
    const char *name;
} eventhub_event_desc_t;

static const eventhub_event_desc_t g_event_table[] = {
    /* 系统 / 电源 */
    {EVENTHUB_EV_SYS_POWER_ON, "sys.power_on"},
    {EVENTHUB_EV_SYS_POWER_OFF, "sys.power_off"},
    {EVENTHUB_EV_SYS_SLEEP_ENTER, "sys.sleep_enter"},
    {EVENTHUB_EV_SYS_SLEEP_EXIT, "sys.sleep_exit"},
    {EVENTHUB_EV_SYS_SCREENSAVER_ENTER, "sys.screensaver_enter"},
    {EVENTHUB_EV_SYS_SCREENSAVER_EXIT, "sys.screensaver_exit"},
    {EVENTHUB_EV_SYS_AUTO_POWEROFF, "sys.auto_poweroff"},
    {EVENTHUB_EV_SYS_FORMAT_DONE, "sys.format_done"},
    {EVENTHUB_EV_SYS_FACTORY_DONE, "sys.factory_done"},
    {EVENTHUB_EV_SYS_BATTERY_LOW, "sys.battery_low"},
    {EVENTHUB_EV_SYS_OVER_TEMP, "sys.over_temp"},
    {EVENTHUB_EV_SYS_STATE_CHANGED, "sys.state_changed"},
    {EVENTHUB_EV_SYS_MODE_CHANGED, "sys.mode_changed"},
    {EVENTHUB_EV_SYS_CFG_CHANGED, "sys.cfg_changed"},
    {EVENTHUB_EV_SYS_OP_REJECTED, "sys.op_rejected"},

    /* 物理按键 */
    {EVENTHUB_EV_KEY_PRESSED, "key.pressed"},
    {EVENTHUB_EV_KEY_RELEASED, "key.released"},

    /* 媒体 */
    {EVENTHUB_EV_MEDIA_REC_START, "media.rec_start"},
    {EVENTHUB_EV_MEDIA_REC_STOP, "media.rec_stop"},
    {EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE, "media.rec_segment_done"},
    {EVENTHUB_EV_MEDIA_PHOTO_DONE, "media.photo_done"},
    {EVENTHUB_EV_MEDIA_ERROR, "media.error"},
    {EVENTHUB_EV_MEDIA_PLAYBACK_START, "media.playback_start"},
    {EVENTHUB_EV_MEDIA_PLAYBACK_STOP, "media.playback_stop"},

    /* 存储 */
    {EVENTHUB_EV_SD_INSERT, "sd.insert"},
    {EVENTHUB_EV_SD_REMOVE, "sd.remove"},
    {EVENTHUB_EV_SD_FULL, "sd.full"},
    {EVENTHUB_EV_SD_ERROR, "sd.error"},
    {EVENTHUB_EV_FILE_LIST_CHANGED, "file.list_changed"},

    /* 网络 / APP */
    {EVENTHUB_EV_WIFI_CONNECTED, "wifi.connected"},
    {EVENTHUB_EV_WIFI_DISCONNECTED, "wifi.disconnected"},
    {EVENTHUB_EV_APP_CONNECTED, "app.connected"},
    {EVENTHUB_EV_APP_DISCONNECTED, "app.disconnected"},
    {EVENTHUB_EV_APP_COMMAND, "app.command"},
    {EVENTHUB_EV_WIFI_SCAN_DONE, "wifi.scan_done"},
    {EVENTHUB_EV_WIFI_MODE_CHANGED, "wifi.mode_changed"},
    {EVENTHUB_EV_WIFI_AP_STARTED, "wifi.ap_started"},
    {EVENTHUB_EV_WIFI_AP_STOPPED, "wifi.ap_stopped"},
    {EVENTHUB_EV_WIFI_CONNECT_FAIL, "wifi.connect_fail"},
    {EVENTHUB_EV_NET_IP_CHANGED, "net.ip_changed"},
    {EVENTHUB_EV_NET_TYPE_CHANGED, "net.type_changed"},
    {EVENTHUB_EV_BT_STATE_CHANGED, "bt.state_changed"},
    {EVENTHUB_EV_BT_RECV_DATA, "bt.recv_data"},

    /* 用户意图（UI → HSM 单向） */
    {EVENTHUB_EV_USH_MODE_SELECT, "ush.mode_select"},
    {EVENTHUB_EV_USH_PAGE_BACK, "ush.page_back"},
    {EVENTHUB_EV_USH_REC_START, "ush.rec_start"},
    {EVENTHUB_EV_USH_REC_STOP, "ush.rec_stop"},
    {EVENTHUB_EV_USH_PHOTO_SNAP, "ush.photo_snap"},
    {EVENTHUB_EV_USH_PHOTO_DELAY, "ush.photo_delay"},
    {EVENTHUB_EV_USH_PHOTO_DELAY_CANCEL, "ush.photo_delay_cancel"},
    {EVENTHUB_EV_USH_PB_PREV, "ush.pb_prev"},
    {EVENTHUB_EV_USH_PB_NEXT, "ush.pb_next"},
    {EVENTHUB_EV_USH_PB_DELETE, "ush.pb_delete"},
    {EVENTHUB_EV_USH_USB_MODE_SELECT, "ush.usb_mode_select"},
    {EVENTHUB_EV_USH_CFG_UPDATE, "ush.cfg_update"},
    {EVENTHUB_EV_USH_USER_ACTIVITY, "ush.user_activity"},
    {EVENTHUB_EV_USH_WIFI_SWITCH, "ush.wifi_switch"},
    {EVENTHUB_EV_USH_FORMAT_SD, "ush.format_sd"},
    {EVENTHUB_EV_USH_FACTORY_RESET, "ush.factory_reset"},

    /* 界面 */
    {EVENTHUB_EV_UI_REFRESH, "ui.refresh"},
    {EVENTHUB_EV_UI_TOAST, "ui.toast"},

    /* 外设 */
    {EVENTHUB_EV_USB_INSERT, "usb.insert"},
    {EVENTHUB_EV_USB_REMOVE, "usb.remove"},
    {EVENTHUB_EV_USB_MODE_CHANGED, "usb.mode_changed"},
    {EVENTHUB_EV_BATTERY_LEVEL, "device.battery_level"},
    {EVENTHUB_EV_TEMPERATURE, "device.temperature"},
    {EVENTHUB_EV_ETH_LINK_CHANGED, "eth.link_changed"},

    /* 海思 SDK 组件域（recordmng / storagemng / filemng） */
    {EVENTHUB_EV_RECMNG_FILE_BEGIN, "sdkhi.recmng.file_begin"},
    {EVENTHUB_EV_RECMNG_FILE_END, "sdkhi.recmng.file_end"},
    {EVENTHUB_EV_RECMNG_MANUAL_SPLIT_FILE_END, "sdkhi.recmng.manual_split_file_end"},
    {EVENTHUB_EV_RECMNG_ERROR, "sdkhi.recmng.error"},
    {EVENTHUB_EV_RECMNG_MUXER_CNT_CHANGE, "sdkhi.recmng.muxer_cnt_change"},
    {EVENTHUB_EV_RECMNG_TASK_START, "sdkhi.recmng.task_start"},
    {EVENTHUB_EV_RECMNG_TASK_STOP, "sdkhi.recmng.task_stop"},
    {EVENTHUB_EV_RECMNG_TASK_AUTO_STOP, "sdkhi.recmng.task_auto_stop"},
    {EVENTHUB_EV_STORAGEMNG_DEV_UNPLUGED, "sdkhi.storagemng.dev_unpluged"},
    {EVENTHUB_EV_STORAGEMNG_DEV_CONNECTING, "sdkhi.storagemng.dev_connecting"},
    {EVENTHUB_EV_STORAGEMNG_DEV_ERROR, "sdkhi.storagemng.dev_error"},
    {EVENTHUB_EV_STORAGEMNG_DEV_CONNECT_FAILED, "sdkhi.storagemng.dev_connect_failed"},
    {EVENTHUB_EV_STORAGEMNG_FS_CHECKING, "sdkhi.storagemng.fs_checking"},
    {EVENTHUB_EV_STORAGEMNG_FS_CHECK_FAILED, "sdkhi.storagemng.fs_check_failed"},
    {EVENTHUB_EV_STORAGEMNG_FS_EXCEPTION, "sdkhi.storagemng.fs_exception"},
    {EVENTHUB_EV_STORAGEMNG_MOUNTED, "sdkhi.storagemng.mounted"},
    {EVENTHUB_EV_STORAGEMNG_MOUNT_FAILED, "sdkhi.storagemng.mount_failed"},
    {EVENTHUB_EV_FILEMNG_SCAN_COMPLETED, "sdkhi.filemng.scan_completed"},
    {EVENTHUB_EV_FILEMNG_SCAN_FAIL, "sdkhi.filemng.scan_fail"},
    {EVENTHUB_EV_FILEMNG_SPACE_FULL, "sdkhi.filemng.space_full"},
    {EVENTHUB_EV_FILEMNG_SPACE_ENOUGH, "sdkhi.filemng.space_enough"},
    {EVENTHUB_EV_FILEMNG_REPAIR_BEGIN, "sdkhi.filemng.repair_begin"},
    {EVENTHUB_EV_FILEMNG_REPAIR_END, "sdkhi.filemng.repair_end"},
    {EVENTHUB_EV_FILEMNG_REPAIR_FAILED, "sdkhi.filemng.repair_failed"},
    {EVENTHUB_EV_FILEMNG_UNIDENTIFICATION, "sdkhi.filemng.unidentification"},
};

#define EVENTHUB_EVENT_COUNT ((int)(sizeof(g_event_table) / sizeof(g_event_table[0])))

int eventhub_app_init(void)
{
    int ret = 0;
    int i = 0;

    ret = eventhub_init();
    if (ret != EVENTHUB_OK)
    {
        EVENT_LOG_E("eventhub init failed: %d", ret);
        return ret;
    }

    /* 事件已注册（重复调用 app_init，或上次 init 后 hub 被底层重建）时
     * EXIST 视为成功，保证本接口幂等且可自愈 */
    for (i = 0; i < EVENTHUB_EVENT_COUNT; i++)
    {
        ret = eventhub_register_event(g_event_table[i].event_id, g_event_table[i].name);
        if ((ret != EVENTHUB_OK) && (ret != EVENTHUB_ERR_EXIST))
        {
            EVENT_LOG_E("register event %s failed: %d", g_event_table[i].name, ret);
            eventhub_deinit();
            return ret;
        }
    }

    EVENT_LOG_I("eventhub app init ok, %d events registered", EVENTHUB_EVENT_COUNT);
    return EVENTHUB_OK;
}

int eventhub_app_deinit(void)
{
    int i = 0;

    for (i = 0; i < EVENTHUB_EVENT_COUNT; i++)
    {
        eventhub_unregister_event(g_event_table[i].event_id);
    }

    return eventhub_deinit();
}
