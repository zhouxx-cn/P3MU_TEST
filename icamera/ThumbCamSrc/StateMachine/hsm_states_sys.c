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
#include "param_apply.h"
#include "net_api.h"
#include "storage_ctrl.h"
#include "param_api.h"
#include "global_filepath.h"
#include "rec_ctrl.h"

/* 处理 MSG_CFG_UPDATE：全流程在 param_apply 门面内，本函数只做解析与回执发布 */
static void handle_cfg_update(void *param)
{
    const cfg_msg_t *msg = (const cfg_msg_t *)param;
    int rc;
    int eff;
    int32_t err = 0;

    if (msg == NULL)
    {
        HSM_WARN("cfg_update: empty payload");
        return;
    }

    rc = param_apply_set(msg->cfg_id, &msg->value);
    if (rc < 0)
    {
        eff = PARAM_APPLY_EFF_REJECTED; /* 拒绝：错误码经回执 payload 携带（4 字节） */
        err = (int32_t)rc;
        HSM_WARN("cfg %d rejected: rc=%d", msg->cfg_id, rc);
        (void)eventhub_publish_simple(EVENTHUB_EV_SYS_CFG_CHANGED, msg->cfg_id, eff, &err, sizeof(err));
        return;
    }

    eff = rc; /* PA_OK=已生效 / PA_PENDING=下次录像生效 */
    HSM_INFO("cfg %d applied, eff=%d", msg->cfg_id, eff);
    /* 回执：UI 设置页/状态栏按需刷新（当前值经 ThumCam_HSM_GetConfig 读取） */
    (void)eventhub_publish_simple(EVENTHUB_EV_SYS_CFG_CHANGED, msg->cfg_id, eff, NULL, 0);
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
        sysctrl_ui_stop_pushstream(); /* 关送显 */
        hsm_set_screen_off(false);    /* 清掉残留屏保信号（值未变时为幂等空操作） */
        hsm_update_backlight();       /* 背光单点含 POWER_OFF → 灭 */
        HSM_INFO("POWER_OFF enter: system power off");
        return HSM_HANDLED();

    case HSM_INIT_SIG:
        /* 叶子态无初始子态，静默忽略引擎初始化询问（否则落 default 刷告警） */
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HSM_INFO("POWER_OFF exit: booting");
        return HSM_HANDLED();

    case MSG_KEY_POWER_SHORT:
        /* 开机（input_key_ctrl → eventhub KEY 域 → hsm_event.c）：
         * SYS_WORKING 的 HSM_INIT_SIG 会进入 REC_GROUP（开机停录像域待机） */
        return HSM_TRAN(&working_state);

    case MSG_USER_ACTIVITY:
    case MSG_KEY_POWER_LONG:
    case MSG_SAVER_TIMEOUT:
    case MSG_SLEEP_TIMEOUT:
    case MSG_AUTO_POWEROFF:
    case MSG_BAT_LOW:
    case MSG_OVER_TEMP:
        /* 待命基态：定时器超时/用户活动/告警类事件无业务意义，静默吞掉
         *（周期性重投的定时器事件不进 default 告警，避免关机态日志噪音） */
        return HSM_HANDLED();

    case MSG_USB_INSERT:
        HSM_INFO("POWER_OFF: usb insert, charge only");
        return HSM_HANDLED();

    default:
        HSM_WARN("POWER_OFF: unknown event %d", e->sig);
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
        HSM_INFO("PRODUCT_TEST enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HSM_INFO("PRODUCT_TEST exit");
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
        hsm_set_screen_off(false); /* 清开机前的屏保信号残留（值未变时为幂等空操作） */
        hsm_update_backlight();    /* 开机即亮屏；背光单点管理（见 hsm_internal.c） */
        sysctrl_ui_start_pushstream();
        /* TODO(业务层): 打开 ISP/VPSS 通路、3A/EIS/重力传感器
             * （原 IDLE_PREVIEW 的通路职责上移：所有拍摄业务共享，EXIT 不关） */
        HSM_INFO("WORKING enter");
        return HSM_HANDLED();

    case HSM_INIT_SIG:
        /* 工作状态默认业务：录像组 */
        return HSM_TRAN(&rec_group_state);

    case HSM_EXIT_SIG:
        HSM_INFO("WORKING exit: shutdown");
        return HSM_HANDLED();

        /* ---- 以下为全局事件（子状态不处理时上浮到这里） ---- */

    case MSG_SD_REMOVE:
        /* SD 拔出：录像家族自身会先收到（其父态未拦截则到此），
             * 统一停录像/弹窗/落录像域待机；其他状态弹窗提示后停留原状态 */
        HSM_INFO("WORKING: sd removed, popup warn\n");
        return HSM_TRAN(&rec_group_state);

    case MSG_USB_INSERT:
        /* USB 插入：停止当前业务（录像则停录）后切 USB_GROUP。
             * 本兜底让"非预览态插 USB"在任意子状态下都生效：
             * 跳转时源业务状态链的 EXIT 会被执行，业务层在 EXIT 里停录/停拍。 */
        HSM_INFO("WORKING: usb insert, stop current business\n");
        return HSM_TRAN(&usb_group_state);

    case MSG_BAT_LOW:
        /* TODO(业务层): 弹低电提示；业务层监测到临界电量再投关机事件 */
        HSM_INFO("WORKING: battery low, popup warn\n");
        return HSM_HANDLED();

    case MSG_OVER_TEMP:
        /* TODO(业务层): 停止编码并弹过热提示；严重过热由业务投递关机 */
        HSM_INFO("WORKING: over temperature, stop encode\n");
        return HSM_HANDLED();

    case MSG_KEY_POWER_LONG:
        /* 长按电源：关机（全局生效，含屏保/休眠/录像/USB 各态） */
        return HSM_TRAN(&power_off_state);

    case MSG_KEY_POWER_SHORT:
        /* WORKING 态电源键短按：亮/熄屏切换。屏保是 screen_off 信号不是状态，
             * 只翻转标志与背光，业务状态不跳转、录像不中断 */
        hsm_set_screen_off(!ThumCam_HSM_IsScreenOff());
        return HSM_HANDLED();

    case MSG_USER_ACTIVITY:
        /* 用户活动：计时已在派发线程重置（thumcam_hsm.c is_user_activity），
             * 事件本身无业务动作，静默处理避免透传 default 告警 */
        return HSM_HANDLED();

    case MSG_CFG_UPDATE:
        /* 配置类意图统一在此处理（任意 WORKING 子状态生效） */
        handle_cfg_update(e->param);
        return HSM_HANDLED();

    case MSG_WIFI_SWITCH:
    {
        /* WiFi 开关：不走配置，即时生效（重启默认关闭） */
        int v = (e->param != NULL) ? *(const int *)e->param : -1;
        if (v == 0 || v == 1)
        {
            if (net_set_ap_switch(v) != 0)
            {
                HSM_WARN("wifi switch -> %d failed", v);
            }
        }
        return HSM_HANDLED();
    }

    case MSG_FORMAT_SD:
        HSM_WARN("format sd!\n");
        return HSM_HANDLED();

    case MSG_FACTORY_RESET:
        HSM_WARN("factory reset!\n");
        return HSM_HANDLED();

    case MSG_AUTO_POWEROFF:
        /* 自动关机 */
        return HSM_TRAN(&power_off_state);

    case MSG_SLEEP_TIMEOUT:
        /* 休眠超时兜底：能上浮到这里说明子状态拒绝休眠（录像中/拍照中、USB 中、
             * 回放中等工作状态），直接丢弃 */
        return HSM_HANDLED();

    case MSG_SAVER_TIMEOUT:
        /* 屏保超时：置 screen_off 信号熄屏（WORKING 内统一生效，业务状态不退出、
             * 录像不中断）；已在息屏则只刷新标志 */
        hsm_set_screen_off(true);
        return HSM_HANDLED();

    default:
        HSM_WARN("WORKING: drop event!! %d", e->sig);
        return HSM_UNHANDLED();
    }
}

hsm_t working_state = {
    .name = "WORKING",
    .parent = &top_state,
    .state_func = HSM_STATE_FUNC(working_state_func),
};

/* ==================================================================================
 * SYS_SLEEP 休眠：关 ISP/VENC/音频；唤醒回录像域待机（组）
 * （从原 hsm_states_preview.c 移入：省电状态并入系统生命周期域）
 *
 * 屏保不是状态而是信号（screen_off 标志）：息屏期间业务状态不退出、录像不中断，
 * 背光统一由 hsm_internal.c 的 hsm_update_backlight() 单点管理
 * （screen_off 或处于 SYS_SLEEP/POWER_OFF 时灭，否则亮）。
 * 休眠是真正的状态跳转：进出本态时由 ENTRY/EXIT 触发背光单点重算。
 * ================================================================================== */
static HSM_RET_T sys_sleep_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        sysctrl_ui_stop_pushstream(); /* 关送显 */
        hsm_set_screen_off(false);    /* 休眠吞掉屏保信号（值未变时为幂等空操作） */
        hsm_update_backlight();       /* 背光单点含本态 → 灭 */
        HSM_INFO("SYS_SLEEP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        sysctrl_ui_start_pushstream(); /* 开送显 */
        hsm_update_backlight();        /* 离开休眠：按 screen_off 决定背光亮灭 */
        HSM_INFO("SYS_SLEEP exit");
        return HSM_HANDLED();

    case MSG_USER_ACTIVITY:
    case MSG_KEY_POWER_SHORT:
        /* 任意键唤醒（原始按键 → USER_ACTIVITY / 电源键短按），回录像域待机（组）。
             * MSG_KEY_POWER_LONG 不在此处理：上浮给 SYS_WORKING 统一关机 */
        return HSM_TRAN(&rec_group_state);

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
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(sys_sleep_state_func),
};
