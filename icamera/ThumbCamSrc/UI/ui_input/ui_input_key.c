/**
 * @file    ui_input_key.c
 * @brief   输入源 1：物理按键（eventhub KEY 域订阅桥）。
 *
 * @details
 *  按键硬件扫描/消抖/长按判定已独立到 SystemCtrl/input_key_ctrl.c，
 *  该模块把原始按键发布到 eventhub(0x02 KEY 域)。本文件是 UI 侧的
 *  "订阅桥"：订阅 KEY_PRESSED / KEY_RELEASED，映射为逻辑键码后经
 *  ui_msgq 投递 UI_EVT_KEY 给 UI 线程（焦点导航、弹窗拦截）。
 *
 *  电源键（EVENTHUB_KEY_POWER）不投给 LVGL：电源键语义（开机/亮熄屏/关机）
 *  由状态机直接处理，UI 无消费点。
 */
#include "ui_input.h"
#include "ui_msgq.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include <string.h>

static eventhub_subscriber_t s_key_sub = EVENTHUB_SUB_INVALID;
static const eventhub_subscriber_t SUB_INVALID = EVENTHUB_SUB_INVALID;
static int s_inited = 0;

/* eventhub 按键码 → UI 逻辑键码 */
static ui_key_code_t map_hub_key(int32_t code)
{
    switch (code)
    {
    case EVENTHUB_KEY_UP:
        return UI_KEY_UP;
    case EVENTHUB_KEY_DOWN:
        return UI_KEY_DOWN;
    case EVENTHUB_KEY_OK:
        return UI_KEY_OK;
    default: /* 电源键等 UI 不消费 */
        return UI_KEY_NONE;
    }
}

/* 组装并投递按键事件 */
static void post_key(ui_key_code_t code, ui_key_act_t act)
{
    ui_event_t evt;
    if (code == UI_KEY_NONE)
    {
        return;
    }
    evt.type = UI_EVT_KEY;
    evt.u.key.code = code;
    evt.u.key.act = act;
    ui_msgq_post(&evt);
}

/* hub 派发线程上下文：只投队列，不碰 LVGL */
static int key_event_cb(const eventhub_event_t *event, void *user_data)
{
    (void)user_data;
    if (event == NULL)
    {
        return -1;
    }

    switch (event->event_id)
    {
    case EVENTHUB_EV_KEY_PRESSED:
        post_key(map_hub_key(event->arg1), UI_KEY_ACT_PRESS);
        break;
    case EVENTHUB_EV_KEY_RELEASED:
        post_key(map_hub_key(event->arg1), UI_KEY_ACT_RELEASE);
        break;
    default:
        break;
    }
    return 0;
}

void ui_input_key_inject(ui_key_code_t code, ui_key_act_t act)
{
    post_key(code, act);
}

int ui_input_key_start(void)
{
    int ret;

    if (s_inited)
    {
        return UI_OK;
    }

    ret = eventhub_create_subscriber("ui_key", EVENTHUB_DELIVER_ASYNC, key_event_cb, NULL, &s_key_sub);
    if (ret != EVENTHUB_OK)
    {
        UI_LOGE("create key subscriber failed: %d", ret);
        return UI_ERR;
    }
    if (eventhub_subscribe(s_key_sub, EVENTHUB_EV_KEY_PRESSED) != EVENTHUB_OK ||
        eventhub_subscribe(s_key_sub, EVENTHUB_EV_KEY_RELEASED) != EVENTHUB_OK)
    {
        UI_LOGE("subscribe key events failed");
        eventhub_destroy_subscriber(s_key_sub);
        s_key_sub = SUB_INVALID;
        return UI_ERR;
    }

    s_inited = 1;
    UI_LOGI("ui_input_key bridge start (eventhub 0x02 KEY domain)");
    return UI_OK;
}

void ui_input_key_stop(void)
{
    if (s_inited)
    {
        eventhub_destroy_subscriber(s_key_sub);
        s_key_sub = SUB_INVALID;
        s_inited = 0;
        UI_LOGI("ui_input_key bridge stop");
    }
}
