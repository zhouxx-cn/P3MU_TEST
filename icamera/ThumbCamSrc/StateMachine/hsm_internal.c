/**
 * @file    thumcam_hsm_internal.c
 * @brief   HFSM 框架内部结构
 */

#include <stdbool.h>

#include "hsm_internal.h"

/* 工作模式存储 + MODE_CHANGED 反向发布（仅状态机内部使用，声明见 hsm_internal.h） */
void hsm_set_work_mode(thumcam_work_mode_e mode)
{
    int prev;

    if (mode < 0 || mode >= THUMCAM_MODE_MAX)
    {
        HSM_WARN("bad work mode %d", (int)mode);
        return;
    }

    pthread_mutex_lock(&g_hfsm.q_lock);
    prev = g_hfsm.work_mode;
    g_hfsm.work_mode = (int)mode;
    pthread_mutex_unlock(&g_hfsm.q_lock);

    if (prev != (int)mode)
    {
        /* 反向发布：UI 状态栏/页面按模式回执刷新 */
        int ret = eventhub_publish_simple(EVENTHUB_EV_SYS_MODE_CHANGED, (int32_t)mode, 0, NULL, 0);
        if (ret != EVENTHUB_OK)
        {
            HSM_WARN("publish mode_changed(%d) failed: %d", mode, ret);
        }
        HSM_INFO("work mode: %d -> %d", prev, (int)mode);
    }
}

/* 发布"意图被拒绝"回执：UI 订阅 SYS_OP_REJECTED 后提示用户（各状态文件共用） */
HSM_RET_T hsm_reject(int32_t ush_event_id, const char *why)
{
    int ret =
        eventhub_publish_simple(EVENTHUB_EV_SYS_OP_REJECTED, ush_event_id, 0, why, why ? (uint32_t)strlen(why) + 1 : 0);
    if (ret != EVENTHUB_OK)
    {
        HSM_WARN("publish op_rejected(%d) failed: %d", ush_event_id, ret);
    }
    return HSM_HANDLED();
}
