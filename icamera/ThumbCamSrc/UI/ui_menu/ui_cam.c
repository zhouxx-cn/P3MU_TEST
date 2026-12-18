/**
 * @file    ui_cam.c
 * @brief   UI 业务瘦控制器实现：意图发布 + eventhub 订阅 + 页面栈导航。
 *
 * 线程模型：
 *   - eventhub 订阅回调运行在 hub 派发线程，只做 ui_msgq_post（UI_EVT_BIZ）；
 *   - 全部业务状态缓存（s_mode/s_recording/s_hsm_state…）只在 UI 线程读写
 *     （ui_cam_on_biz / 意图接口 / 页面查询），无跨线程竞争。
 */
#include "ui_cam.h"
#include "ui_msgq.h"
#include "ui_page.h"
#include "ui_popup.h"
#include "ui_lang.h"
#include "thumcam_hsm.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "param_apply.h" /* CFG_ID_ID_*：参数域 ID 权威定义 */
#include <string.h>

/* ---------------- 内部状态（仅 UI 线程访问） ---------------- */
static ui_work_mode_t s_mode = UI_MODE_RECORD;
static ui_work_mode_t s_last_shoot_mode = UI_MODE_RECORD; /* 进入回放/设置前的拍摄模式 */
static int s_recording = 0;
static int s_rec_seconds = 0;
static ui_hsm_state_t s_hsm_state = UI_HSM_UNKNOWN;
static eventhub_subscriber_t s_sub = EVENTHUB_SUB_INVALID;
static int s_inited = 0;

/* ---------------- UI 线程广播 ---------------- */
static void biz_post(ui_biz_type_t type, int32_t value, int32_t aux)
{
    ui_event_t evt;
    evt.type = UI_EVT_BIZ;
    evt.u.biz.type = type;
    evt.u.biz.value = value;
    evt.u.biz.aux = aux;
    ui_msgq_post(&evt);
}

/* ---------------- eventhub 订阅回调（hub 线程） ---------------- */
/* SYS_STATE_CHANGED payload = 目标状态名（见 thumcam_hsm.c publish_state_changed） */
static ui_hsm_state_t map_hsm_state(const char *name)
{
    if (name == NULL)
    {
        return UI_HSM_UNKNOWN;
    }
    if (0 == strcmp(name, "POWER_OFF"))
    {
        return UI_HSM_POWER_OFF;
    }
    if (0 == strcmp(name, "PRODUCT_TEST"))
    {
        return UI_HSM_PRODUCT_TEST;
    }
    if (0 == strcmp(name, "SYS_SLEEP"))
    {
        return UI_HSM_SYS_SLEEP;
    }
    if (0 == strcmp(name, "PLAYBACK"))
    {
        return UI_HSM_PLAYBACK;
    }
    if (0 == strcmp(name, "SETTING_MENU"))
    {
        return UI_HSM_SETTING;
    }
    if (0 == strncmp(name, "REC_", 4))
    {
        return UI_HSM_REC;
    }
    if (0 == strncmp(name, "PHOTO_", 6))
    {
        return UI_HSM_PHOTO;
    }
    if (0 == strncmp(name, "USB_", 4))
    {
        return UI_HSM_USB;
    }
    return UI_HSM_UNKNOWN;
}

static int biz_event_cb(const eventhub_event_t *event, void *user_data)
{
    (void)user_data;
    if (event == NULL)
    {
        return -1;
    }

    switch (event->event_id)
    {
    case EVENTHUB_EV_SYS_STATE_CHANGED:
        biz_post(UI_BIZ_HSM_STATE, (int32_t)map_hsm_state((const char *)event->payload), 0);
        break;

    case EVENTHUB_EV_SYS_MODE_CHANGED:
        biz_post(UI_BIZ_MODE, event->arg1, 0);
        break;

    case EVENTHUB_EV_SYS_CFG_CHANGED:
        biz_post(UI_BIZ_CFG, event->arg1, event->arg2);
        break;

    case EVENTHUB_EV_SYS_FORMAT_DONE:
        biz_post(UI_BIZ_FORMAT_DONE, event->arg1, 0);
        break;

    case EVENTHUB_EV_SYS_FACTORY_DONE:
        biz_post(UI_BIZ_FACTORY_DONE, event->arg1, 0);
        break;

    case EVENTHUB_EV_SYS_OP_REJECTED:
        biz_post(UI_BIZ_OP_REJECT, event->arg1, 0);
        break;

    case EVENTHUB_EV_MEDIA_REC_START:
        biz_post(UI_BIZ_REC_STATE, 1, 0);
        break;

    case EVENTHUB_EV_MEDIA_REC_STOP:
        biz_post(UI_BIZ_REC_STATE, 0, 0);
        break;

    case EVENTHUB_EV_SD_INSERT:
        biz_post(UI_BIZ_SDCARD, 0, 1);
        break;

    case EVENTHUB_EV_SD_REMOVE:
        biz_post(UI_BIZ_SDCARD, 0, 0);
        break;

    case EVENTHUB_EV_SD_FULL:
    case EVENTHUB_EV_SD_ERROR:
        biz_post(UI_BIZ_SDCARD, 0, 2);
        break;

    default:
        break;
    }
    return 0;
}

/* ---------------- 初始化 ---------------- */
void ui_cam_init(void)
{
    static const eventhub_event_id_t sub_events[] = {
        EVENTHUB_EV_SYS_STATE_CHANGED, EVENTHUB_EV_SYS_MODE_CHANGED, EVENTHUB_EV_SYS_CFG_CHANGED,
        EVENTHUB_EV_SYS_OP_REJECTED,   EVENTHUB_EV_MEDIA_REC_START,  EVENTHUB_EV_MEDIA_REC_STOP,
        EVENTHUB_EV_SD_INSERT,         EVENTHUB_EV_SD_REMOVE,        EVENTHUB_EV_SD_FULL,
        EVENTHUB_EV_SD_ERROR,          EVENTHUB_EV_SYS_FORMAT_DONE,  EVENTHUB_EV_SYS_FACTORY_DONE,
    };
    unsigned i;
    int ret;

    if (s_inited)
    {
        return;
    }

    ret = eventhub_create_subscriber("ui_cam", EVENTHUB_DELIVER_ASYNC, biz_event_cb, NULL, &s_sub);
    if (ret != EVENTHUB_OK)
    {
        UI_LOGE("ui_cam create subscriber failed: %d", ret);
        return;
    }
    for (i = 0; i < UI_ARRAY_SIZE(sub_events); i++)
    {
        if (eventhub_subscribe(s_sub, sub_events[i]) != EVENTHUB_OK)
        {
            UI_LOGE("ui_cam subscribe 0x%08X failed", sub_events[i]);
        }
    }

    /* 初始模式广播（状态栏/预览页提示对齐默认录像模式） */
    biz_post(UI_BIZ_MODE, s_mode, 0);
    s_inited = 1;
    UI_LOGI("ui_cam init ok (intent publisher + state subscriber)");
}

/* ---------------- 意图发布 ---------------- */
static int publish_ush(eventhub_event_id_t event_id, int32_t arg1, int32_t arg2)
{
    int ret;

    if (!s_inited)
    {
        return UI_ERR_STATE;
    }
    /* 屏保息屏/休眠中不产生业务意图：按键仅用于唤醒（HSM 处理原始 KEY 事件）*/
    if (ThumCam_HSM_IsScreenOff() || s_hsm_state == UI_HSM_SYS_SLEEP)
    {
        UI_LOGD("drop intent 0x%08X (screen_off or sleep)", event_id);
        return UI_ERR_STATE;
    }

    ret = eventhub_publish_simple(event_id, arg1, arg2, NULL, 0);
    if (ret != EVENTHUB_OK)
    {
        UI_LOGE("publish ush 0x%08X failed: %d", event_id, ret);
        return UI_ERR;
    }
    return UI_OK;
}

int ui_cam_intent_mode_select(ui_work_mode_t mode)
{
    if (mode >= UI_MODE_MAX)
    {
        return UI_ERR_PARAM;
    }
    return publish_ush(EVENTHUB_EV_USH_MODE_SELECT, mode, 0);
}

int ui_cam_intent_page_back(void)
{
    return publish_ush(EVENTHUB_EV_USH_PAGE_BACK, s_last_shoot_mode, 0);
}

int ui_cam_intent_rec_start(int submode)
{
    return publish_ush(EVENTHUB_EV_USH_REC_START, submode, 0);
}

int ui_cam_intent_rec_stop(void)
{
    return publish_ush(EVENTHUB_EV_USH_REC_STOP, 0, 0);
}

int ui_cam_intent_photo_snap(void)
{
    return publish_ush(EVENTHUB_EV_USH_PHOTO_SNAP, 0, 0);
}

int ui_cam_intent_photo_delay(int seconds)
{
    return publish_ush(EVENTHUB_EV_USH_PHOTO_DELAY, seconds, 0);
}

int ui_cam_intent_photo_delay_cancel(void)
{
    return publish_ush(EVENTHUB_EV_USH_PHOTO_DELAY_CANCEL, 0, 0);
}

int ui_cam_intent_pb_prev(void)
{
    return publish_ush(EVENTHUB_EV_USH_PB_PREV, 0, 0);
}

int ui_cam_intent_pb_next(void)
{
    return publish_ush(EVENTHUB_EV_USH_PB_NEXT, 0, 0);
}

int ui_cam_intent_pb_delete(int index)
{
    return publish_ush(EVENTHUB_EV_USH_PB_DELETE, index, 0);
}

int ui_cam_intent_usb_mode_select(int mode)
{
    return publish_ush(EVENTHUB_EV_USH_USB_MODE_SELECT, mode, 0);
}

int ui_cam_intent_cfg_update(int cfg_id, int value)
{
    if (cfg_id < 0 || cfg_id >= CFG_ID_MAX)
    {
        return UI_ERR_PARAM;
    }
    return publish_ush(EVENTHUB_EV_USH_CFG_UPDATE, cfg_id, value);
}

int ui_cam_intent_wifi_switch(int on)
{
    return publish_ush(EVENTHUB_EV_USH_WIFI_SWITCH, on ? 1 : 0, 0);
}

int ui_cam_intent_format_sd(void)
{
    return publish_ush(EVENTHUB_EV_USH_FORMAT_SD, 0, 0);
}

int ui_cam_intent_factory_reset(void)
{
    return publish_ush(EVENTHUB_EV_USH_FACTORY_RESET, 0, 0);
}

/* ---------------- 状态查询 ---------------- */
ui_work_mode_t ui_cam_mode(void)
{
    return s_mode;
}

ui_work_mode_t ui_cam_last_shoot_mode(void)
{
    return s_last_shoot_mode;
}

int ui_cam_is_recording(void)
{
    return s_recording;
}

/* ---------------- 业务回执（UI 线程） ---------------- */
void ui_cam_on_biz(const ui_evt_biz_t *biz)
{
    ui_page_t *top;

    if (!biz)
    {
        return;
    }

    switch (biz->type)
    {
    case UI_BIZ_MODE:
    {
        ui_work_mode_t m = (ui_work_mode_t)biz->value;
        if (m >= UI_MODE_MAX || m == s_mode)
        {
            break;
        }
        /* 进入回放/设置页前记住拍摄模式，退出时经 PAGE_BACK 恢复 */
        if ((m == UI_MODE_PLAYBACK || m == UI_MODE_SETTING) && s_mode <= UI_MODE_SLOW)
        {
            s_last_shoot_mode = s_mode;
        }
        s_mode = m;
        UI_LOGI("mode -> %d", s_mode);
        break;
    }

    case UI_BIZ_REC_STATE:
        s_recording = biz->value ? 1 : 0;
        s_rec_seconds = s_recording ? biz->aux : 0;
        break;

    case UI_BIZ_HSM_STATE:
        s_hsm_state = (ui_hsm_state_t)biz->value;
        /* 页面导航权威在状态机：按状态回执驱动页面栈 */
        top = ui_page_top();
        switch (s_hsm_state)
        {
        case UI_HSM_PLAYBACK:
            if (!top || top->id != UI_PAGE_PLAYBACK)
            {
                ui_page_push(UI_PAGE_PLAYBACK);
            }
            break;
        case UI_HSM_SETTING:
            if (!top || top->id != UI_PAGE_SETTING)
            {
                ui_page_push(UI_PAGE_SETTING);
            }
            break;
        case UI_HSM_REC:
            /* 录像模式页（开机停组待机/停录待机同一叶子）：弹出回放/设置/菜单等上层页面 */
            while (top && top->id != UI_PAGE_PREVIEW)
            {
                ui_page_pop();
                top = ui_page_top();
            }
            break;
        case UI_HSM_USB:
            /* TODO(业务层): 弹 USB 模式选择框，确认后 ui_cam_intent_usb_mode_select() */
            UI_LOGI("usb group, wait mode select");
            break;
        default:
            break;
        }
        break;

    case UI_BIZ_CFG:
        /* 参数设置回执：拒绝时提示（生效状态 aux，详见 param_apply 回执语义） */
        if (biz->aux == PARAM_APPLY_EFF_REJECTED)
        {
            ui_popup_toast(ui_lang_tr(UI_STR_CFG_FAIL), 1200);
        }
        break;

    case UI_BIZ_FORMAT_DONE:
        ui_popup_busy_hide();
        ui_popup_toast(ui_lang_tr((biz->value == 0) ? UI_STR_FORMAT_DONE : UI_STR_CFG_FAIL), 1200);
        break;

    case UI_BIZ_FACTORY_DONE:
        ui_popup_busy_hide();
        ui_popup_toast(ui_lang_tr((biz->value == 0) ? UI_STR_FACTORY_DONE : UI_STR_CFG_FAIL), 1200);
        break;

    case UI_BIZ_OP_REJECT:
        /* 意图被状态机拒绝（录像中拍照、USB 态操作等）；页面保持现状，
         * TODO(业务层): 按被拒事件 ID 提示本地化文案 */
        UI_LOGW("intent 0x%08X rejected by hsm", biz->value);
        break;

    default:
        break;
    }
}

/* ---------------- 1Hz 业务滴答（预览页定时器） ---------------- */
void ui_cam_tick_1hz(void)
{
    if (s_recording)
    {
        s_rec_seconds++;
        biz_post(UI_BIZ_REC_STATE, 1, s_rec_seconds);
    }
}
