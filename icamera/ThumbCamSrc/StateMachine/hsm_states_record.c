/**
 * @file    hsm_states_record.c
 * @brief   录像家族状态（普通/延时/慢动作）
*/

#include <stdint.h>
#include "rec_ctrl.h"
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "xrs_video.h"

/* ==================================================================================
 * 录像起停 ↔ UI 联动（状态壳阶段由 HSM 代发 MEDIA 域广播；
 * 媒体层落地后，真实编码起停的确认发布移交媒体层，此处可降级为兜底）
 * UI 侧：ui_cam 订阅 MEDIA_REC_START/STOP → UI_BIZ_REC_STATE → 红点闪烁/录制计时
 * ================================================================================== */
static void rec_notify_start(thumcam_rec_submode_e sub)
{
    /* arg1 = 录像模式（0 普通 / 1 延时 / 2 慢动作，与 EVENTHUB_REC_MODE_* 数值对齐） */
    int ret = eventhub_publish_simple(EVENTHUB_EV_MEDIA_REC_START, (int32_t)sub, 0, NULL, 0);
    if (ret != EVENTHUB_OK)
    {
        HSM_WARN("publish media_rec_start(%d) failed: %d", (int)sub, ret);
    }
}

static void rec_notify_stop(void)
{
    /* arg1 = 停止原因：状态壳阶段统一 0（正常停止）；
     * SD 拔出/关机/插 USB 等收尾原因待媒体层落地后细分 */
    int ret = eventhub_publish_simple(EVENTHUB_EV_MEDIA_REC_STOP, 0, 0, NULL, 0);
    if (ret != EVENTHUB_OK)
    {
        HSM_WARN("publish media_rec_stop failed: %d", ret);
    }
}

/* ==================================================================================
 * REC_GROUP 录像父状态：开机默认业务域（开机停在本组待机，不做开机即录）。
 *
 * 双形态模型：叶子（REC_NORMAL 等）= "录像中"；组本身 = "停录待机的模式页"——
 * REC_STOP 统一由组裁决 HSM_TRAN 回组（引擎保证：目标为激活祖先时祖先不重
 * ENTRY，收尾由叶子 EXIT 执行；组 ENTRY/EXIT 只在跨域进出时触发，域资源不抖动）。
 * 组函数用 is_page 区分形态：停组专属事件（休眠/USB/拍照/PB/停录）按形态分派；
 * REC_START/MODE_SELECT 不分形态：停组态=分派/切换，录像中由叶子先拒。
 * ================================================================================== */
static HSM_RET_T rec_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    int is_page = (me->current == &rec_group_state); /* 停录待机=停在组；录像中=停在叶子 */

    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        HSM_INFO("REC_GROUP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HSM_INFO("REC_GROUP exit");
        return HSM_HANDLED();

    case MSG_REC_START: /* 开始录像 = 启动当前模式对应的录像叶子（进入即录） */
        if (!is_page)
        {
            HSM_WARN("REC_GROUP: rec_start rejected while recording");
            return hsm_reject(EVENTHUB_EV_USH_REC_START, "recording");
        }
        Xrs_Video_StartEncode();
        switch ((thumcam_work_mode_e)g_hfsm.work_mode)
        {
        case THUMCAM_MODE_TIMELAPSE:
            return HSM_TRAN(&rec_timelapse_state);
        case THUMCAM_MODE_SLOW:
            return HSM_TRAN(&rec_slow_motion_state);
        case THUMCAM_MODE_RECORD:
        default:
            return HSM_TRAN(&rec_normal_state);
        }

    case MSG_REC_STOP: /* OK 停录统一由组裁决：录像中切回本组待机, 停组态重复停止忽略 */
        if (is_page)
        {
            HSM_WARN("REC_GROUP: rec_stop ignored (idle)");
            return HSM_HANDLED();
        }
        Xrs_Video_StopEncode();
        return HSM_TRAN(&rec_group_state);

    case MSG_MODE_SELECT: /* 切换模式选择 */
        if (!is_page)
        {
            HSM_WARN("REC_GROUP: mode_select rejected while recording");
            return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "recording");
        }
        int sel_mode = hsm_int_param(e->param);
        switch ((thumcam_work_mode_e)sel_mode)
        {
        case THUMCAM_MODE_RECORD:
        case THUMCAM_MODE_TIMELAPSE:
        case THUMCAM_MODE_SLOW:
            /* 已在录像组待机：只换工作模式角标 */
            hsm_set_work_mode((thumcam_work_mode_e)sel_mode);
            return HSM_HANDLED();
        case THUMCAM_MODE_PHOTO:
            hsm_set_work_mode(THUMCAM_MODE_PHOTO);
            return HSM_TRAN(&photo_group_state);
        case THUMCAM_MODE_PLAYBACK:
            hsm_set_work_mode(THUMCAM_MODE_PLAYBACK);
            return HSM_TRAN(&playback_state);
        case THUMCAM_MODE_SETTING:
            hsm_set_work_mode(THUMCAM_MODE_SETTING);
            return HSM_TRAN(&setting_menu_state);
        default:
            HSM_WARN("REC_GROUP: bad mode %d", sel_mode);
            return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "bad mode");
        }

    case MSG_PAGE_BACK: /* 返回拍摄模式：拍照→拍照组待机，录像族→录像组待机；录像中无页面返回语义 */
        if (!is_page)
        {
            return HSM_HANDLED();
        }
        return HSM_TRAN(hsm_page_back_target(hsm_int_param(e->param)));

    case MSG_PB_PREV: /* 录像中拒绝；停组态无回放业务，忽略 */
        return is_page ? HSM_HANDLED() : hsm_reject(EVENTHUB_EV_USH_PB_PREV, "recording");
    case MSG_PB_NEXT:
        return is_page ? HSM_HANDLED() : hsm_reject(EVENTHUB_EV_USH_PB_NEXT, "recording");
    case MSG_PB_DELETE:
        return is_page ? HSM_HANDLED() : hsm_reject(EVENTHUB_EV_USH_PB_DELETE, "recording");

    case MSG_PHOTO_SNAP: /* 录像中拒绝拍照；停组态切拍照域（单拍进入即拍一张） */
        if (!is_page)
        {
            HSM_WARN("REC_GROUP: photo rejected while recording");
            return hsm_reject(EVENTHUB_EV_USH_PHOTO_SNAP, "recording");
        }
        hsm_set_work_mode(THUMCAM_MODE_PHOTO); /* 停组拍一张也切拍照域 */
        return HSM_TRAN(&photo_single_state);

    case MSG_PHOTO_DELAY: /* 录像中拒绝；停组态进入倒计时拍照（param = 秒，0 用已配置值） */
        if (!is_page)
        {
            HSM_WARN("REC_GROUP: photo_delay rejected while recording");
            return hsm_reject(EVENTHUB_EV_USH_PHOTO_DELAY, "recording");
        }
        if (hsm_int_param(e->param) > 0)
        {
            ThumCam_HSM_SetDelayPhotoSeconds(hsm_int_param(e->param));
        }
        hsm_set_work_mode(THUMCAM_MODE_PHOTO); /* 倒计时属拍照域 */
        return HSM_TRAN(&photo_delay_state);

    case HSM_INIT_SIG: /* 结构组对 INIT 返回 UNHANDLED 即"停组待机"（不设默认子状态下钻） */
        return HSM_UNHANDLED();

    case MSG_SLEEP_TIMEOUT: /* 录像中拒绝休眠；停组态无编码业务，允许休眠 */
        if (!is_page)
        {
            return HSM_HANDLED();
        }
        return HSM_TRAN(&sys_sleep_state);

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t rec_group_state = {
    .name = "REC_GROUP",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(rec_group_state_func),
};

/* ---------------------------- REC_NORMAL 普通录像 ---------------------------- */
static HSM_RET_T rec_normal_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        HSM_INFO("REC_NORMAL enter: start record");
        rec_task_start();
        rec_notify_start(THUMCAM_REC_SUB_NORMAL);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        HSM_INFO("REC_NORMAL exit: stop record");
        rec_task_stop();
        rec_notify_stop();
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        HSM_INFO("REC_NORMAL: segment rollover");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t rec_normal_state = {
    .name = "REC_NORMAL",
    .parent = &rec_group_state,
    .state_func = HSM_STATE_FUNC(rec_normal_state_func),
};

/* --------------------------- REC_TIMELAPSE 延时录像 --------------------------- */
static HSM_RET_T rec_timelapse_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        HSM_INFO("REC_TIMELAPSE enter");
        rec_notify_start(THUMCAM_REC_SUB_TIMELAPSE);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        rec_notify_stop();
        HSM_INFO("REC_TIMELAPSE exit");
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        HSM_INFO("REC_TIMELAPSE: segment rollover");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t rec_timelapse_state = {
    .name = "REC_TIMELAPSE",
    .parent = &rec_group_state,
    .state_func = HSM_STATE_FUNC(rec_timelapse_state_func),
};

/* --------------------------- REC_SLOW_MOTION 慢动作 --------------------------- */
static HSM_RET_T rec_slow_motion_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        HSM_INFO("REC_SLOW_MOTION enter");
        rec_notify_start(THUMCAM_REC_SUB_SLOW);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        rec_notify_stop();
        HSM_INFO("REC_SLOW_MOTION exit");
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        HSM_INFO("REC_SLOW_MOTION: segment rollover");
        return HSM_HANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t rec_slow_motion_state = {
    .name = "REC_SLOW_MOTION",
    .parent = &rec_group_state,
    .state_func = HSM_STATE_FUNC(rec_slow_motion_state_func),
};
