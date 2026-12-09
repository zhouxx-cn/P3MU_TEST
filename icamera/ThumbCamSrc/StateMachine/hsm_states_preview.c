/**
 * @file    hsm_states_preview.c
 * @brief   预览与省电状态（暗态组/待机/屏保/休眠）
 */

#include <stdint.h>
#include "sysctrl_ui.h"
#include "system_ctrl.h"
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"

/* ==================================================================================
 * IDLE_PREVIEW 待机预览（常态）
 * ================================================================================== */
static HSM_RET_T idle_preview_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层):
             * 1. 打开 ISP/VPSS 通路，YUV 直送 LCD；
             * 2. 开启 3A / EIS / 重力传感器；
             * 3. VENC、AAC 保持关闭；
             * 4. 点亮屏幕。
             * 注意：EXIT 不关 ISP，保证切录像快起。 */
        HWSLOT("IDLE_PREVIEW enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* 切录像/拍照等复用 ISP，不关；只有切休眠/关机才真正关 */
        return HSM_HANDLED();

    /* ---- 业务入口（意图由 UI 经 eventhub USH 域发布，hsm_event.c 翻译） ---- */
    case MSG_MODE_SELECT:
        /* ▲▼ 切模式 / 菜单选择：拍摄模式记住即可；回放/设置切状态 */
        switch ((thumcam_work_mode_e)(intptr_t)e->param)
        {
        case THUMCAM_MODE_PLAYBACK:
            hsm_set_work_mode(THUMCAM_MODE_PLAYBACK);
            return HSM_TRAN(&playback_state);
        case THUMCAM_MODE_SETTING:
            hsm_set_work_mode(THUMCAM_MODE_SETTING);
            return HSM_TRAN(&setting_menu_state);
        case THUMCAM_MODE_RECORD:
        case THUMCAM_MODE_PHOTO:
        case THUMCAM_MODE_TIMELAPSE:
            hsm_set_work_mode((thumcam_work_mode_e)(intptr_t)e->param);
            return HSM_HANDLED();
        default:
            return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "bad mode");
        }

    case MSG_PAGE_BACK:
        /* 预览态收到返回：恢复参数中的拍摄模式（无害规范化） */
        if ((intptr_t)e->param >= THUMCAM_MODE_RECORD && (intptr_t)e->param <= THUMCAM_MODE_TIMELAPSE)
        {
            hsm_set_work_mode((thumcam_work_mode_e)(intptr_t)e->param);
        }
        return HSM_HANDLED();

    case MSG_REC_START:
        /* 统一录像入口：param 区分 普通/延时/慢动作 */
        switch ((thumcam_rec_submode_e)(intptr_t)e->param)
        {
        case THUMCAM_REC_SUB_TIMELAPSE:
            return HSM_TRAN(&rec_timelapse_state);
        case THUMCAM_REC_SUB_SLOW:
            return HSM_TRAN(&rec_slow_motion_state);
        case THUMCAM_REC_SUB_NORMAL:
        default:
            return HSM_TRAN(&rec_normal_state);
        }

    case MSG_REC_STOP:
        /* 未在录像，忽略 */
        return HSM_HANDLED();

    case MSG_PHOTO_SNAP:
        return HSM_TRAN(&photo_single_state);

    case MSG_PHOTO_DELAY:
        /* 倒计时定时拍照（param = 秒，0 用已配置值） */
        if ((intptr_t)e->param > 0)
        {
            ThumCam_HSM_SetDelayPhotoSeconds((int)(intptr_t)e->param);
        }
        return HSM_TRAN(&photo_delay_state);

    case MSG_PB_PREV:
    case MSG_PB_NEXT:
    case MSG_PB_DELETE:
        /* 预览态无回放业务，忽略 */
        return HSM_HANDLED();

    /* ---- 超时/硬件 ---- */
    case MSG_SAVER_TIMEOUT:
        /* 屏保用"保留跳转"进入：只关背光，预览业务不中断 */
        return HSM_TRAN_KEEP(&screen_saver_state);

    case MSG_SLEEP_TIMEOUT:
        /* 预览态允许休眠 */
        return HSM_TRAN(&sys_sleep_state);

    case MSG_USB_INSERT:
        return HSM_TRAN(&usb_group_state);

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t idle_preview_state = {
    .name = "IDLE_PREVIEW",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(idle_preview_state_func),
};

/* ==================================================================================
 * SCREEN_DARK_GROUP 暗态组（纯结构组）：屏保/休眠的共同父态
 *
 * 背光亮灭是"暗态"的状态属性，统一收敛到组 ENTRY/EXIT 单点管理：
 *   - 组 ENTRY（亮屏态 → 暗态）：关背光；
 *   - 组 EXIT（暗态 → 亮屏态/关机）：开背光；
 *   - 组内互迁（屏保↔休眠）不重触发组 ENTRY/EXIT，灯保持灭，
 *     杜绝旧结构"屏保 EXIT 开灯 → 休眠 ENTRY 再关灯"的闪屏；
 *   - 新增暗态（如低电灭屏）挂到本组下即自动继承背光策略。
 * 注意：暗态中长按关机时组 EXIT 会先开灯，POWER_OFF 的 ENTRY 随即关掉。
 * 纯结构组：不写 INIT、不作 HSM_TRAN 目标，业务事件全部上浮给子态。
 * ================================================================================== */
static HSM_RET_T screen_dark_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        sysctrl_set_backlight_enable(0);
        HWSLOT("SCREEN_DARK_GROUP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        sysctrl_set_backlight_enable(1);
        HWSLOT("SCREEN_DARK_GROUP exit");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t screen_dark_group_state = {
    .name = "SCREEN_DARK_GROUP",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(screen_dark_group_state_func),
};

/* ==================================================================================
 * SCREEN_SAVER 屏保：背光由暗态组管理，ISP/VENC 不动；业务（录像）无缝续跑
 *
 * 屏保是"叠加态"：进入时用 HSM_TRAN_KEEP，引擎不会退出源业务状态链，
 * 因此录像态进屏保时 REC_NORMAL/REC_GROUP 的 EXIT 不会被执行 —— 录像不中断。
 * 唤醒时用 HSM_RESUME，只发屏保的 EXIT，不重发业务链的 ENTRY —— 录像不重启。
 * 被保留的业务状态保存在引擎的 me->saved 里。
 * ================================================================================== */
static HSM_RET_T screen_saver_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* me->saved 由 HSM_TRAN_KEEP 保存，即进入屏保前的业务状态 */
        /* 背光由 SCREEN_DARK_GROUP 的 ENTRY 统一关闭；ISP/VENC/AAC 保持现状（业务未退出） */
        HWSLOT("SCREEN_SAVER enter, keep=%s", me->saved ? me->saved->name : "NULL");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* 背光由 SCREEN_DARK_GROUP 的 EXIT 统一恢复（组内切休眠时不误开灯） */
        HWSLOT("SCREEN_SAVER exit");
        return HSM_HANDLED();

    /* ---- 唤醒类事件：恢复进入屏保前的业务状态（业务链不重启） ----
     * 普通按键（UP/DOWN/OK）在 KEY 域被翻译为 MSG_USER_ACTIVITY；
     * UI 在屏保期间不下发业务意图（见 ui_cam），故唤醒只靠原始按键与电源键。
     * 常见业务意图加入唤醒列表作防御（如 APP 远程下发，事件被吞不重复执行）。 */
    case MSG_USER_ACTIVITY:
    case MSG_KEY_POWER_SHORT:
    case MSG_MODE_SELECT:
    case MSG_REC_START:
    case MSG_REC_STOP:
    case MSG_PHOTO_SNAP:
        if (me->saved == NULL)
        {
            /* 兜底：理论上不会发生（屏保只能由 HSM_TRAN_KEEP 进入） */
            return HSM_TRAN(&idle_preview_state);
        }
        return HSM_RESUME();

    case MSG_SAVER_TIMEOUT:
        /* 已在屏保，吞掉 */
        return HSM_HANDLED();

    case MSG_SLEEP_TIMEOUT:
        /* 屏保中休眠超时：只有"进入前是预览态"才允许休眠；
             * 录像等业务态屏保中不允许休眠（录像继续） */
        if (me->saved == &idle_preview_state)
        {
            return HSM_TRAN(&sys_sleep_state);
        }
        return HSM_HANDLED();

    default:
        /* 其余业务事件（分片结束、停止录像等）由引擎上浮给被保留的业务链 */
        return HSM_UNHANDLED();
    }
}

hsm_t screen_saver_state = {
    .name = "SCREEN_SAVER",
    .parent = &screen_dark_group_state,
    .state_func = HSM_STATE_FUNC(screen_saver_state_func),
};

/* ==================================================================================
 * SYS_SLEEP 休眠：背光由暗态组管理；本态关 ISP/VENC/音频，任意按键唤醒回预览
 * ================================================================================== */
static HSM_RET_T sys_sleep_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        sysctrl_ui_stop_pushstream(); /* 关送显 */
        HSM_INFO("SYS_SLEEP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        sysctrl_ui_start_pushstream(); /* 开送显 */
        HSM_INFO("SYS_SLEEP exit");
        return HSM_HANDLED();

    case MSG_USER_ACTIVITY:
    case MSG_KEY_POWER_SHORT:
        /* 任意键唤醒（原始按键 → USER_ACTIVITY / 电源键短按），回待机预览。
             * MSG_KEY_POWER_LONG 不在此处理：上浮给 SYS_WORKING 统一关机 */
        return HSM_TRAN(&idle_preview_state);

    case MSG_SLEEP_TIMEOUT:
    case MSG_SAVER_TIMEOUT:
        /* 已休眠，吞掉超时事件 */
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t sys_sleep_state = {
    .name = "SYS_SLEEP",
    .parent = &screen_dark_group_state,
    .state_func = HSM_STATE_FUNC(sys_sleep_state_func),
};
