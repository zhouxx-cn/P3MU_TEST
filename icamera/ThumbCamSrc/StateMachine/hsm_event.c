/**
 * @file    hsm_event.c
 * @brief   eventhub → HSM 全量事件桥（状态机的唯一事件入口）
 *
 * 订阅 eventhub 各域事件，翻译为 ThumCam_HSM_PostEvent 的 MSG_* 入队，
 * 由状态机做业务裁决。归属 StateMachine：ThumCam_HSM_Start() 内部创建订阅者，
 * ThumCam_HSM_Stop() 内部注销；业务侧无需显式调用，也不必 include 本头。
 *
 * 订阅清单（与 UI-HSM-事件全量清单.md 对齐）：
 *   - 0x08 USH  用户意图：UI 消费按键后的业务语义（模式/快门/回放/配置…）
 *   - 0x02 KEY  原始按键：电源键语义（无 UI 上下文）+ 其它键作为用户活动唤醒源
 *   - 0x01 SYS  电池/温度告警
 *   - 0x04 STORAGE / 0x07 DEVICE：SD 拔出 / USB 插拔
 *   - 0x03 MEDIA：拍照完成 / 录像分片完成
 *
 * 反方向（HSM → eventhub）不经过本文件：状态/模式/配置/拒绝回执由
 * thumcam_hsm.c / hsm_states_*.c 直接发布（见 thumcam_hsm.h 架构说明）。
 */

#include <stdio.h>
#include <string.h>

#include "hsm_event.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "thumcam_hsm.h"

static eventhub_subscriber_t g_bridge_sub = EVENTHUB_SUB_INVALID;
static int g_bridge_inited = 0;

static int bridge_event_cb(const eventhub_event_t *event, void *user_data)
{
    (void)user_data;
    if (event == NULL)
    {
        return -1;
    }

    switch (event->event_id)
    {
    /* ---- 用户意图（USH 域）：arg 直接映射为 MSG param ---- */
    case EVENTHUB_EV_USH_MODE_SELECT:
        ThumCam_HSM_PostEvent(MSG_MODE_SELECT, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_PAGE_BACK:
        ThumCam_HSM_PostEvent(MSG_PAGE_BACK, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_REC_START:
        ThumCam_HSM_PostEvent(MSG_REC_START, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_REC_STOP:
        ThumCam_HSM_PostEvent(MSG_REC_STOP, NULL);
        break;
    case EVENTHUB_EV_USH_PHOTO_SNAP:
        ThumCam_HSM_PostEvent(MSG_PHOTO_SNAP, NULL);
        break;
    case EVENTHUB_EV_USH_PHOTO_DELAY:
        ThumCam_HSM_PostEvent(MSG_PHOTO_DELAY, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_PHOTO_DELAY_CANCEL:
        ThumCam_HSM_PostEvent(MSG_PHOTO_DELAY_CANCEL, NULL);
        break;
    case EVENTHUB_EV_USH_PB_PREV:
        ThumCam_HSM_PostEvent(MSG_PB_PREV, NULL);
        break;
    case EVENTHUB_EV_USH_PB_NEXT:
        ThumCam_HSM_PostEvent(MSG_PB_NEXT, NULL);
        break;
    case EVENTHUB_EV_USH_PB_DELETE:
        ThumCam_HSM_PostEvent(MSG_PB_DELETE, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_USB_MODE_SELECT:
        ThumCam_HSM_PostEvent(MSG_USB_MODE_SELECT, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_USH_CFG_UPDATE:
        /* arg1 = cfg_id, arg2 = value，打包为 (cfg_id << 16) | value（见 thumcam_hsm.h） */
        ThumCam_HSM_PostEvent(MSG_CFG_UPDATE, (void *)(intptr_t)((((uint32_t)event->arg1 & 0xFFFFu) << 16) |
                                                                 ((uint32_t)event->arg2 & 0xFFFFu)));
        break;
    case EVENTHUB_EV_USH_USER_ACTIVITY:
        ThumCam_HSM_PostEvent(MSG_USER_ACTIVITY, NULL);
        break;

    /* ---- 原始按键（KEY 域）：电源键直通；其余键作为用户活动（唤醒源） ---- */
    case EVENTHUB_EV_KEY_PRESSED:
        if (event->arg1 == EVENTHUB_KEY_POWER)
        {
            ThumCam_HSM_PostEvent((event->arg2 == 1) ? MSG_KEY_POWER_LONG : MSG_KEY_POWER_SHORT, NULL);
        }
        else
        {
            /* UP/DOWN/OK 等普通按键：不携带业务语义，仅重置计时并唤醒屏保/休眠。
             * 业务动作由 UI 消费按键后经 USH 域下发。 */
            ThumCam_HSM_PostEvent(MSG_USER_ACTIVITY, NULL);
        }
        break;
    case EVENTHUB_EV_KEY_RELEASED:
        /* 抬起沿无业务语义，忽略 */
        break;

    /* ---- 硬件 / 外设 ---- */
    case EVENTHUB_EV_USB_INSERT:
        ThumCam_HSM_PostEvent(MSG_USB_INSERT, NULL);
        break;
    case EVENTHUB_EV_USB_REMOVE:
        ThumCam_HSM_PostEvent(MSG_USB_REMOVE, NULL);
        break;
    case EVENTHUB_EV_SD_REMOVE:
        ThumCam_HSM_PostEvent(MSG_SD_REMOVE, NULL);
        break;
    case EVENTHUB_EV_SYS_BATTERY_LOW:
        ThumCam_HSM_PostEvent(MSG_BAT_LOW, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_SYS_OVER_TEMP:
        ThumCam_HSM_PostEvent(MSG_OVER_TEMP, (void *)(intptr_t)event->arg1);
        break;

    /* ---- 业务完成（MEDIA 域） ---- */
    case EVENTHUB_EV_MEDIA_PHOTO_DONE:
        ThumCam_HSM_PostEvent(MSG_PHOTO_DONE, NULL);
        break;
    case EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE:
        ThumCam_HSM_PostEvent(MSG_REC_SEGMENT_DONE, NULL);
        break;

    default:
        break;
    }
    return 0;
}

int hsm_event_init(void)
{
    static const eventhub_event_id_t sub_events[] = {
        /* 用户意图 */
        EVENTHUB_EV_USH_MODE_SELECT,
        EVENTHUB_EV_USH_PAGE_BACK,
        EVENTHUB_EV_USH_REC_START,
        EVENTHUB_EV_USH_REC_STOP,
        EVENTHUB_EV_USH_PHOTO_SNAP,
        EVENTHUB_EV_USH_PHOTO_DELAY,
        EVENTHUB_EV_USH_PHOTO_DELAY_CANCEL,
        EVENTHUB_EV_USH_PB_PREV,
        EVENTHUB_EV_USH_PB_NEXT,
        EVENTHUB_EV_USH_PB_DELETE,
        EVENTHUB_EV_USH_USB_MODE_SELECT,
        EVENTHUB_EV_USH_CFG_UPDATE,
        EVENTHUB_EV_USH_USER_ACTIVITY,
        /* 原始按键 */
        EVENTHUB_EV_KEY_PRESSED,
        /* 硬件 / 外设 */
        EVENTHUB_EV_USB_INSERT,
        EVENTHUB_EV_USB_REMOVE,
        EVENTHUB_EV_SD_REMOVE,
        EVENTHUB_EV_SYS_BATTERY_LOW,
        EVENTHUB_EV_SYS_OVER_TEMP,
        /* 业务完成 */
        EVENTHUB_EV_MEDIA_PHOTO_DONE,
        EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE,
    };
    size_t i;
    int ret;

    ret = eventhub_create_subscriber("hsm_event", EVENTHUB_DELIVER_SYNC, bridge_event_cb, NULL, &g_bridge_sub);
    if (ret != EVENTHUB_OK)
    {
        HSM_ERR("create hsm_event subscriber failed: %d", ret);
        return -1;
    }

    for (i = 0; i < sizeof(sub_events) / sizeof(sub_events[0]); i++)
    {
        ret = eventhub_subscribe(g_bridge_sub, sub_events[i]);
        if (ret != EVENTHUB_OK)
        {
            HSM_ERR("subscribe event 0x%08X failed: %d", sub_events[i], ret);
            eventhub_destroy_subscriber(g_bridge_sub);
            return -1;
        }
    }

    g_bridge_inited = 1;
    HSM_INFO("hsm_event init ok, %d events subscribed", (int)(sizeof(sub_events) / sizeof(sub_events[0])));
    return 0;
}

void hsm_event_uninit(void)
{
    if (g_bridge_inited)
    {
        eventhub_destroy_subscriber(g_bridge_sub);
        g_bridge_inited = 0;
        HSM_WARN("hsm_event uninit done");
    }
}
