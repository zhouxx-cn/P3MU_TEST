/**
 * @file    hsm_states_sys.c
 * @brief   系统与生命周期状态（关机/产测/工作父态）
 */

#include <stdint.h>
#include <string.h>
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "sysctrl_ui.h"
#include "system_ctrl.h"

/* ==================================================================================
 * 辅助函数（仅本文件使用，均在派发线程上下文调用）
 * ================================================================================== */

/* 处理 MSG_CFG_UPDATE：写内存配置，屏保/自动关机超时立即生效（只改内存不碰硬件） */
static void handle_cfg_update(void *param)
{
    int cfg_id = (int)(((uintptr_t)param >> 16) & 0xFFFFu);
    int value = (int)((uintptr_t)param & 0xFFFFu);

    if (cfg_id < 0 || cfg_id >= EVENTHUB_CFG_ID_MAX)
    {
        HSM_WARN("cfg_update: bad cfg_id %d", cfg_id);
        return;
    }

    g_hfsm.cfg_values[cfg_id] = value;
    HSM_INFO("cfg[%d] = %d", cfg_id, value);

    /* 超时类配置立即生效（秒 → 毫秒；休眠超时暂无 UI 配置项，保持原值） */
    if (cfg_id == EVENTHUB_CFG_SAVER_TIMEOUT || cfg_id == EVENTHUB_CFG_AUTO_POWEROFF)
    {
        int saver_ms, sleep_ms, autooff_ms;
        ThumCam_HSM_GetTimeouts(&saver_ms, &sleep_ms, &autooff_ms);
        if (cfg_id == EVENTHUB_CFG_SAVER_TIMEOUT)
        {
            saver_ms = value * 1000;
        }
        else
        {
            autooff_ms = value * 1000;
        }
        ThumCam_HSM_SetTimeouts(saver_ms, sleep_ms, autooff_ms);
    }

    /* 回执：UI 设置页/状态栏按需刷新 */
    (void)eventhub_publish_simple(EVENTHUB_EV_SYS_CFG_CHANGED, cfg_id, value, NULL, 0);
}

/* ==================================================================================
 * SYS_ROOT 直接子状态
 * ================================================================================== */

/* ---------------------------------- 关机状态 ---------------------------------- */
static HSM_RET_T power_off_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        sysctrl_ui_stop_pushstream();    /* 关送显 */
        sysctrl_set_backlight_enable(0); /* 灭屏 */
        HSM_INFO("POWER_OFF enter: system power off");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HWSLOT("POWER_OFF exit: booting");
        return HSM_HANDLED();

    case MSG_KEY_POWER_SHORT:
        /* 开机（input_key_ctrl → eventhub KEY 域 → hsm_event.c）：
         * SYS_WORKING 的 HSM_INIT_SIG 会继续进入 IDLE_PREVIEW */
        return HSM_TRAN(&working_state);

    case MSG_USB_INSERT:
        /* 关机状态插 USB：仅充电，不自动开机 */
        HWSLOT("POWER_OFF: usb insert, charge only");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t power_off_state = {
    .name = "POWER_OFF",
    .parent = &top_state,
    .state_func = HSM_STATE_FUNC(power_off_state_func),
};

/* ---------------------------------- 产测模式 ---------------------------------- */
static HSM_RET_T product_test_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 关预览；加载产测私有 WiFi；启动产测指令服务。
             * 当前阶段仅搭建状态壳，具体产测业务后续实现。 */
        HWSLOT("PRODUCT_TEST enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HWSLOT("PRODUCT_TEST exit");
        return HSM_HANDLED();

    case MSG_PRODUCT_TEST_EXIT:
        /* 产测标记消失 / 收到退出指令 → 关机 */
        return HSM_TRAN(&power_off_state);

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t product_test_state = {
    .name = "PRODUCT_TEST",
    .parent = &top_state,
    .state_func = HSM_STATE_FUNC(product_test_state_func),
};

/* ==================================================================================
 * SYS_WORKING 超级父状态：SD 拔出 / 低电 / 过热 / 关机 全局事件统一处理
 * ================================================================================== */
static HSM_RET_T working_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        sysctrl_set_backlight_enable(1);
        sysctrl_ui_start_pushstream();
        HSM_INFO("WORKING enter");
        return HSM_HANDLED();

    case HSM_INIT_SIG:
        /* 工作状态下的默认子状态：待机预览 */
        return HSM_TRAN(&idle_preview_state);

    case HSM_EXIT_SIG:
        HWSLOT("WORKING exit: shutdown");
        return HSM_HANDLED();

        /* ---- 以下为全局事件（子状态不处理时上浮到这里） ---- */

    case MSG_SD_REMOVE:
        /* SD 拔出：录像家族自身会先收到（其父态未拦截则到此），
             * 统一停录像/弹窗/回预览；其他状态弹窗提示后停留原状态 */
        HWSLOT("WORKING: sd removed, popup warn");
        return HSM_TRAN(&idle_preview_state);

    case MSG_USB_INSERT:
        /* USB 插入：停止当前业务（录像则停录）后切 USB_GROUP。
             * 本兜底让"非预览态插 USB"在任意子状态下都生效：
             * 跳转时源业务状态链的 EXIT 会被执行，业务层在 EXIT 里停录/停拍。 */
        HWSLOT("WORKING: usb insert, stop current business");
        return HSM_TRAN(&usb_group_state);

    case MSG_BAT_LOW:
        /* TODO(业务层): 弹低电提示；业务层监测到临界电量再投关机事件 */
        HWSLOT("WORKING: battery low, popup warn");
        return HSM_HANDLED();

    case MSG_OVER_TEMP:
        /* TODO(业务层): 停止编码并弹过热提示；严重过热由业务投递关机 */
        HWSLOT("WORKING: over temperature, stop encode");
        return HSM_HANDLED();

    case MSG_KEY_POWER_LONG:
        /* 长按电源：关机（全局生效，含屏保/休眠/录像/USB 各态） */
        return HSM_TRAN(&power_off_state);

    case MSG_KEY_POWER_SHORT:
        /* WORKING 态电源键短按：亮/熄屏切换。屏保/休眠中的短按由子状态
             * 自行唤醒处理，能上浮到这里说明当前亮屏 → 熄屏（进屏保叠加态） */
        return HSM_TRAN_KEEP(&screen_saver_state);

    case MSG_CFG_UPDATE:
        /* 配置类意图统一在此处理（任意 WORKING 子状态生效） */
        handle_cfg_update(e->param);
        return HSM_HANDLED();

    case MSG_AUTO_POWEROFF:
        /* 自动关机 */
        return HSM_TRAN(&power_off_state);

    case MSG_SLEEP_TIMEOUT:
        /* 休眠超时兜底：能上浮到这里说明子状态（录像家族等）拒绝休眠，
             * 直接丢弃 */
        return HSM_HANDLED();

    case MSG_SAVER_TIMEOUT:
        /* 屏保超时兜底：能上浮到这里说明所有子状态都拒绝屏保，丢弃 */
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t working_state = {
    .name = "WORKING",
    .parent = &top_state,
    .state_func = HSM_STATE_FUNC(working_state_func),
};
