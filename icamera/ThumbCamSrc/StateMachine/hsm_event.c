/**
 * @file    hsm_event.c
 * @brief   HSM 关注消息处理
 *
 * 订阅 各模块 抛出的 eventhub 事件，转投 ThumCam_HSM_PostEvent 入队。
 * 归属 StateMachine：ThumCam_HSM_Start() 内部创建订阅者，ThumCam_HSM_Stop() 内部注销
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
    case EVENTHUB_EV_WIFI_CONNECTED:
    {
        char ssid_buf[128] = {0}; /* 连接事件 ssid 拷贝（供 PostEvent 参数生命周期） */
        const char *ssid = (const char *)eventhub_event_get_payload(event);
        if (ssid != NULL)
        {
            snprintf(ssid_buf, sizeof(ssid_buf), "%s", ssid);
        }
        ThumCam_HSM_PostEvent(MSG_WIFI_CONNECTED, ssid_buf);
        break;
    }
    case EVENTHUB_EV_WIFI_DISCONNECTED:
        ThumCam_HSM_PostEvent(MSG_WIFI_DISCONNECTED, NULL);
        break;
    case EVENTHUB_EV_WIFI_MODE_CHANGED:
        ThumCam_HSM_PostEvent(MSG_WIFI_MODE_CHANGED, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_NET_TYPE_CHANGED:
        ThumCam_HSM_PostEvent(MSG_NET_TYPE_CHANGED, (void *)(intptr_t)event->arg1);
        break;
    case EVENTHUB_EV_ETH_LINK_CHANGED:
        ThumCam_HSM_PostEvent(MSG_ETH_LINK_CHANGED, (void *)(intptr_t)event->arg1);
        break;
    default:
        break;
    }
    return 0;
}

int hsm_event_init(void)
{
    int ret = eventhub_create_subscriber("hsm_event", EVENTHUB_DELIVER_ASYNC, bridge_event_cb, NULL, &g_bridge_sub);
    if (ret != EVENTHUB_OK)
    {
        HSM_ERR("create hsm_event subscriber failed: %d", ret);
        return -1;
    }

    eventhub_subscribe(g_bridge_sub, EVENTHUB_EV_WIFI_CONNECTED);
    eventhub_subscribe(g_bridge_sub, EVENTHUB_EV_WIFI_DISCONNECTED);
    eventhub_subscribe(g_bridge_sub, EVENTHUB_EV_WIFI_MODE_CHANGED);
    eventhub_subscribe(g_bridge_sub, EVENTHUB_EV_NET_TYPE_CHANGED);
    eventhub_subscribe(g_bridge_sub, EVENTHUB_EV_ETH_LINK_CHANGED);

    g_bridge_inited = 1;
    HSM_INFO("hsm_event init ok");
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
