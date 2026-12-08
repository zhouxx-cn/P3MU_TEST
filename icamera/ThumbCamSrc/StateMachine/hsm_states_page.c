/**
 * @file    hsm_states_page.c
 * @brief   页面类业务状态（回放/设置）
 */

#include <stdint.h>
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"

/* ==================================================================================
 * PLAYBACK 文件回放
 * ================================================================================== */
static HSM_RET_T playback_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 关 VENC；初始化解码器；读取 SD 相册列表；
             * 关闭重力画面旋转（回放不需要旋转） */
        HWSLOT("PLAYBACK enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 销毁解码器资源，释放内存 */
        HWSLOT("PLAYBACK exit");
        return HSM_HANDLED();

    case MSG_PB_NEXT:
        /* TODO(业务层): 下一个文件（param = 文件序号）；到最后再翻 → 回到第一个（循环） */
        HWSLOT("PLAYBACK: next (cycle)");
        return HSM_HANDLED();

    case MSG_PB_PREV:
        /* TODO(业务层): 上一个文件；到第一个再翻 → 回到最后一个（循环） */
        HWSLOT("PLAYBACK: prev (cycle)");
        return HSM_HANDLED();

    case MSG_PB_DELETE:
        /* TODO(业务层): 删除指定文件（param = 文件序号）并刷新列表 */
        HWSLOT("PLAYBACK: delete file %d", (int)(intptr_t)e->param);
        return HSM_HANDLED();

    case MSG_PAGE_BACK:
        /* 返回拍摄模式（param = UI 记录的进入前拍摄模式），回预览 */
        if ((intptr_t)e->param >= THUMCAM_MODE_RECORD && (intptr_t)e->param <= THUMCAM_MODE_TIMELAPSE)
        {
            hsm_set_work_mode((thumcam_work_mode_e)(intptr_t)e->param);
        }
        return HSM_TRAN(&idle_preview_state);

    case MSG_SLEEP_TIMEOUT:
        /* 回放属于用户观看场景，不允许自动休眠（用户主动返回预览后才休眠） */
        return HSM_HANDLED();

    case MSG_SAVER_TIMEOUT:
        /* 回放态也允许屏保（只关背光，回放继续） */
        return HSM_TRAN_KEEP(&screen_saver_state);

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t playback_state = {
    .name = "PLAYBACK",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(playback_state_func),
};

/* ==================================================================================
 * SETTING_MENU 设置菜单
 * 原则：只改内存配置，不操作硬件；配置在录像/预览的 ENTRY 中加载生效
 * ================================================================================== */
static HSM_RET_T setting_menu_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): UI 切换设置页面 */
        HWSLOT("SETTING_MENU enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HWSLOT("SETTING_MENU exit");
        return HSM_HANDLED();

    case MSG_PAGE_BACK:
        /* 返回拍摄模式（param = UI 记录的进入前拍摄模式），回预览 */
        if ((intptr_t)e->param >= THUMCAM_MODE_RECORD && (intptr_t)e->param <= THUMCAM_MODE_TIMELAPSE)
        {
            hsm_set_work_mode((thumcam_work_mode_e)(intptr_t)e->param);
        }
        return HSM_TRAN(&idle_preview_state);

    case MSG_SAVER_TIMEOUT:
        /* 菜单页也允许屏保（只关背光） */
        return HSM_TRAN_KEEP(&screen_saver_state);

    case MSG_SLEEP_TIMEOUT:
        /* 菜单操作态不允许自动休眠，防止改配置改一半被挂起 */
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t setting_menu_state = {
    .name = "SETTING_MENU",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(setting_menu_state_func),
};
