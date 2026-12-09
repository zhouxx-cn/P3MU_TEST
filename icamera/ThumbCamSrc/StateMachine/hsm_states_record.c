/**
 * @file    hsm_states_record.c
 * @brief   录像家族状态（普通/延时/慢动作）
*/

#include <stdint.h>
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
 * REC_GROUP 录像父状态：屏蔽休眠、允许屏保、停止录像统一入口、模式键循环切换
 * ================================================================================== */
static HSM_RET_T rec_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 打开 AAC 音频编码；初始化 MP4 封装上下文 */
        HWSLOT("REC_GROUP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 停止 AAC；关闭 MP4 句柄；释放媒体资源 */
        HWSLOT("REC_GROUP exit");
        return HSM_HANDLED();

    case MSG_REC_STOP:
        /* 停止录像统一入口，回待机预览 */
        return HSM_TRAN(&idle_preview_state);

    case MSG_REC_START:
        /* 已在录像：拒绝重复开始 */
        HWSLOT("REC_GROUP: rec_start ignored while recording");
        return hsm_reject(EVENTHUB_EV_USH_REC_START, "already recording");

    case MSG_MODE_SELECT:
        /* 录像中不允许切模式 */
        HWSLOT("REC_GROUP: mode_select ignored while recording");
        return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "recording");

    case MSG_PAGE_BACK:
        /* 录像中无页面返回语义 */
        return HSM_HANDLED();

    case MSG_PB_PREV:
    case MSG_PB_NEXT:
    case MSG_PB_DELETE:
        /* 录像中无回放操作 */
        HWSLOT("REC_GROUP: playback op ignored while recording");
        return hsm_reject((e->sig == MSG_PB_PREV)   ? EVENTHUB_EV_USH_PB_PREV
                          : (e->sig == MSG_PB_NEXT) ? EVENTHUB_EV_USH_PB_NEXT
                                                    : EVENTHUB_EV_USH_PB_DELETE,
                          "recording");

    case MSG_SAVER_TIMEOUT:
        /* 录像中允许屏保：用保留跳转进入，录像状态链不被退出，录像不停 */
        return HSM_TRAN_KEEP(&screen_saver_state);

    case MSG_SLEEP_TIMEOUT:
        /* 录像家族拒绝休眠：上浮由 SYS_WORKING 丢弃 */
        return HSM_UNHANDLED();

    case MSG_SD_REMOVE:
        /* SD 拔出：录像中必须停机，交给 SYS_WORKING 统一处理 */
        return HSM_UNHANDLED();

    case MSG_PHOTO_SNAP:
    case MSG_PHOTO_DELAY:
        /* 录像中不允许拍照（如需录像抓拍功能后续扩展，由业务实现） */
        HWSLOT("REC_GROUP: photo ignored while recording");
        return hsm_reject(EVENTHUB_EV_USH_PHOTO_SNAP, "recording");

    default:
        HSM_WARN("REC_GROUP: unknown event %d", e->sig);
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
        /* TODO(业务层):
             * 1. 读取配置（分辨率/编码格式/分段参数/循环录像/重力旋转）；
             * 2. 启动主码流 VENC；
             * 3. 初始化预录制环形缓存；
             * 4. 启动 MP4 分片封装。 */
        Xrs_Video_StartEncode();
        HWSLOT("REC_NORMAL enter: start record");
        rec_notify_start(THUMCAM_REC_SUB_NORMAL);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 停止 VENC；结束 MP4 写入；回收预录缓存 */
        Xrs_Video_StopEncode();
        HWSLOT("REC_NORMAL exit: stop record");
        rec_notify_stop();
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        /* 分段完成：TODO(业务层) 关闭当前 MP4 段、开启新段（循环录制），
             * 状态不变 */
        HWSLOT("REC_NORMAL: segment rollover");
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
        /* TODO(业务层): 加载缩时间隔参数；配置帧抽取；
             * 时间戳逻辑由媒体工作队列处理（勿阻塞 HFSM 线程） */
        HWSLOT("REC_TIMELAPSE enter");
        rec_notify_start(THUMCAM_REC_SUB_TIMELAPSE);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 停止编码，完成缩时 MP4 输出 */
        HWSLOT("REC_TIMELAPSE exit");
        rec_notify_stop();
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        HWSLOT("REC_TIMELAPSE: segment rollover");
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
        /* TODO(业务层): Sensor 切高帧率；配置 VENC；
             * 时间戳压缩（慢放）由媒体层实现 */
        HWSLOT("REC_SLOW_MOTION enter");
        rec_notify_start(THUMCAM_REC_SUB_SLOW);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 关高帧率，恢复预览帧率 */
        HWSLOT("REC_SLOW_MOTION exit");
        rec_notify_stop();
        return HSM_HANDLED();

    case MSG_REC_SEGMENT_DONE:
        HWSLOT("REC_SLOW_MOTION: segment rollover");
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
