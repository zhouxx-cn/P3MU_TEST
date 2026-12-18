/**
 * @file    hsm_states_usb.c
 * @brief   USB 插入家族状态（仅充电/UVC/存储）
 */

#include <stdint.h>
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"

/* ==================================================================================
 * USB_GROUP USB 插入父状态：插入后弹 UI 选模式；家族内禁止录像拍照
 * ================================================================================== */
static HSM_RET_T usb_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        HSM_INFO("USB_GROUP enter");
        return HSM_HANDLED();

    case HSM_INIT_SIG:
        /* 等待用户选择后由 MSG_USB_MODE_SELECT* 跳到对应子状态 */
        HSM_INFO("USB_GROUP init: popup mode select ui");
        return HSM_UNHANDLED();

    case HSM_EXIT_SIG:
        /* USB 拔出，回录像域待机（组） */
        HSM_INFO("USB_GROUP exit");
        return HSM_HANDLED();

    case MSG_USB_MODE_SELECT:
        switch (hsm_int_param(e->param))
        {
        case THUMCAM_USB_UVC:
            return HSM_TRAN(&usb_uvc_state);
        case THUMCAM_USB_MASS_STORAGE:
            return HSM_TRAN(&usb_mass_storage_state);
        case THUMCAM_USB_CHG_ONLY:
        default:
            return HSM_TRAN(&usb_chg_only_state);
        }

    case MSG_USB_REMOVE:
        /* USB 拔出，回录像域待机（组） */
        HSM_INFO("USB_GROUP: usb removed");
        return HSM_TRAN(&rec_group_state);

    case MSG_USB_INSERT:
        /* 已在 USB 家族：忽略重复的插入事件（避免重进 USB_GROUP 重弹模式选择） */
        HSM_WARN("USB_GROUP: ignore duplicate insert event");
        return HSM_HANDLED();

    case MSG_SLEEP_TIMEOUT:
        /* USB 插入（如 U 盘传输/UVC）期间不自动休眠 */
        HSM_WARN("USB_GROUP: sleep timeout blocked");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t usb_group_state = {
    .name = "USB_GROUP",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(usb_group_state_func),
};

/* ------------------------------ USB 仅充电模式 ------------------------------ */
static HSM_RET_T usb_chg_only_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 充电图标显示；相机业务（预览/回放/设置）可用 */
        HSM_INFO("USB_CHG_ONLY enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 充电图标隐藏；相机业务（预览/回放/设置）不可用 */
        HSM_INFO("USB_CHG_ONLY exit");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t usb_chg_only_state = {
    .name = "USB_CHG_ONLY",
    .parent = &usb_group_state,
    .state_func = HSM_STATE_FUNC(usb_chg_only_state_func),
};

/* -------------------------------- USB UVC 模式 -------------------------------- */
static HSM_RET_T usb_uvc_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): ISP 切 UVC 输出通路；关闭本地 VENC 与 SD 存储 */
        HSM_INFO("USB_UVC enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 关 UVC，恢复本地预览通路 */
        HSM_INFO("USB_UVC exit");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t usb_uvc_state = {
    .name = "USB_UVC",
    .parent = &usb_group_state,
    .state_func = HSM_STATE_FUNC(usb_uvc_state_func),
};

/* --------------------------------- USB U盘模式 --------------------------------- */
static HSM_RET_T usb_mass_storage_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): SD 卡挂载给 USB 主机；本地禁止读写 SD 卡 */
        HSM_INFO("USB_MASS_STORAGE enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 卸载 Mass Storage，SD 卡归还本地 */
        HSM_INFO("USB_MASS_STORAGE exit");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t usb_mass_storage_state = {
    .name = "USB_MASS_STORAGE",
    .parent = &usb_group_state,
    .state_func = HSM_STATE_FUNC(usb_mass_storage_state_func),
};
