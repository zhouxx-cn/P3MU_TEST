/**
 * @file    hsm_internal.c
 * @brief   HFSM 框架内部公共逻辑：工作模式发布 / 意图拒绝回执 / 屏保信号与背光单点
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "hsm_internal.h"
#include "eventhub.h"
#include "system_ctrl.h"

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

/* ==================================================================================
 * 公共跳转助手
 * ================================================================================== */
/* MSG_PAGE_BACK 公共落点：param 为合法拍摄模式时同步工作模式，
 * 返回应回到的拍摄域组（拍照→拍照组待机，其余→录像组待机） */
hsm_t *hsm_page_back_target(intptr_t param)
{
    if (param >= THUMCAM_MODE_RECORD && param <= THUMCAM_MODE_SLOW)
    {
        hsm_set_work_mode((thumcam_work_mode_e)param);
    }
    return (param == THUMCAM_MODE_PHOTO) ? &photo_group_state : &rec_group_state;
}

/* ==================================================================================
 * 屏保信号与背光单点
 *
 * 屏保不是状态而是信号：screen_off 标志表示"息屏中"，业务状态不跳转、
 * 录像不中断；唤醒只翻转标志并点亮背光（见 thumcam_hsm.c 派发线程的唤醒拦截）。
 * 背光统一由 hsm_update_backlight() 判定：
 *   灭 = screen_off（屏保）或处于 SYS_SLEEP（休眠）/ POWER_OFF（关机），其余亮。
 * ================================================================================== */

/*按 screen_off + 当前状态重算背光（必须在派发线程上下文调用，current 权威）*/
void hsm_update_backlight(void)
{
    const hsm_t *cur = g_hfsm.super.current;
    bool dark = g_hfsm.screen_off || cur == &sys_sleep_state || cur == &power_off_state;

    sysctrl_set_backlight_enable(dark ? 0 : 1);
}

/*设置屏保信号并刷新背光
 *（值未变时为幂等空操作：SAVER_TIMEOUT 周期性重投不会重复刷背光与日志；
 *  需要"依 current 重算背光"的 ENTRY 处请显式调 hsm_update_backlight()）*/
void hsm_set_screen_off(bool off)
{
    if (__atomic_load_n(&g_hfsm.screen_off, __ATOMIC_ACQUIRE) == off)
    {
        return;
    }
    __atomic_store_n(&g_hfsm.screen_off, off, __ATOMIC_RELEASE);
    hsm_update_backlight();
    HSM_INFO("screen_off = %d", off ? 1 : 0);
}
