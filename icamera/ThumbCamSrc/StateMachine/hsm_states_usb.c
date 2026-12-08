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
        /* TODO(业务层): 停止所有录像/抓拍业务；弹出模式选择 UI，
             * 等待用户通过 MSG_USB_MODE_SELECT 选择 */
        HWSLOT("USB_GROUP enter: popup mode select ui");
        return HSM_HANDLED();

    case HSM_INIT_SIG:
        /* 默认进入"仅充电"（安全模式）；用户选择后由 MSG_USB_MODE_SELECT
             * 跳到对应子状态 */
        return HSM_TRAN(&usb_chg_only_state);

    case HSM_EXIT_SIG:
        /* USB 拔出，回预览 */
        HWSLOT("USB_GROUP exit: usb removed");
        return HSM_HANDLED();

    case MSG_USB_MODE_SELECT:
        switch ((intptr_t)e->param)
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
        return HSM_TRAN(&idle_preview_state);

    case MSG_USB_INSERT:
        /* 已在 USB 家族：忽略重复的插入事件（避免重进 USB_GROUP 重弹模式选择） */
        return HSM_HANDLED();

    /* ---- 家族级屏蔽：USB 插入期间禁止本地录像/拍照/模式切换/回放 ---- */
    case MSG_REC_START:
    case MSG_REC_STOP:
    case MSG_PHOTO_SNAP:
    case MSG_PHOTO_DELAY:
    case MSG_MODE_SELECT:
    case MSG_PB_PREV:
    case MSG_PB_NEXT:
    case MSG_PB_DELETE:
        HWSLOT("USB_GROUP: rec/photo/mode blocked");
        return hsm_reject((e->sig == MSG_REC_START)     ? EVENTHUB_EV_USH_REC_START
                          : (e->sig == MSG_REC_STOP)    ? EVENTHUB_EV_USH_REC_STOP
                          : (e->sig == MSG_PHOTO_SNAP)  ? EVENTHUB_EV_USH_PHOTO_SNAP
                          : (e->sig == MSG_PHOTO_DELAY) ? EVENTHUB_EV_USH_PHOTO_DELAY
                          : (e->sig == MSG_MODE_SELECT) ? EVENTHUB_EV_USH_MODE_SELECT
                          : (e->sig == MSG_PB_PREV)     ? EVENTHUB_EV_USH_PB_PREV
                          : (e->sig == MSG_PB_NEXT)     ? EVENTHUB_EV_USH_PB_NEXT
                                                        : EVENTHUB_EV_USH_PB_DELETE,
                          "usb mode");

    case MSG_SAVER_TIMEOUT:
        /* USB 模式允许屏保（只关背光） */
        return HSM_TRAN_KEEP(&screen_saver_state);

    case MSG_SLEEP_TIMEOUT:
        /* USB 插入（如 U 盘传输/UVC）期间不自动休眠 */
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
        HWSLOT("USB_CHG_ONLY enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        return HSM_HANDLED();

    default:
        /* 预览/回放/设置类交互由 GUI 层在本模式下处理；
             * 录像/拍照已被 USB_GROUP 屏蔽 */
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
        HWSLOT("USB_UVC enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 关 UVC，恢复本地预览通路 */
        HWSLOT("USB_UVC exit");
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
        HWSLOT("USB_MASS_STORAGE enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 卸载 Mass Storage，SD 卡归还本地 */
        HWSLOT("USB_MASS_STORAGE exit");
        return HSM_HANDLED();

    case MSG_SD_REMOVE:
        /* U 盘模式下 SD 被拔出：交 SYS_WORKING 统一弹窗处理 */
        return HSM_UNHANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t usb_mass_storage_state = {
    .name = "USB_MASS_STORAGE",
    .parent = &usb_group_state,
    .state_func = HSM_STATE_FUNC(usb_mass_storage_state_func),
};
