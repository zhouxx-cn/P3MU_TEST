/**
 * @file    hsm_states_photo.c
 * @brief   拍照家族状态（单拍/倒计时）
*/

#include <stdint.h>
#include "thumcam_hsm.h"
#include "hsm_internal.h"
#include "eventhub.h"
#include "eventhub_events.h"

/* ==================================================================================
 * PHOTO_GROUP 拍照父状态
 * ================================================================================== */
static HSM_RET_T photo_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 初始化 JPEG 抓拍资源 */
        HWSLOT("PHOTO_GROUP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 释放抓拍临时资源 */
        HWSLOT("PHOTO_GROUP exit");
        return HSM_HANDLED();

    case MSG_PHOTO_DONE:
        /* 抓拍完成：立刻回预览（拇指相机使用习惯，不驻留拍照态） */
        return HSM_TRAN(&idle_preview_state);

    case MSG_PHOTO_SNAP:
    case MSG_PHOTO_DELAY:
        /* 拍照进行中：拒绝重复抓拍 */
        HWSLOT("PHOTO_GROUP: snap ignored while shooting");
        return hsm_reject(EVENTHUB_EV_USH_PHOTO_SNAP, "shooting");

    case MSG_SD_REMOVE:
        /* 拍照依赖 SD 卡写文件：拔卡时交 SYS_WORKING 统一处理 */
        return HSM_UNHANDLED();

    default:
        HSM_WARN("PHOTO_GROUP: unknown event %d", e->sig);
        return HSM_UNHANDLED();
    }
}

hsm_t photo_group_state = {
    .name = "PHOTO_GROUP",
    .parent = &working_state,
    .state_func = HSM_STATE_FUNC(photo_group_state_func),
};

/* ---------------------------- PHOTO_SINGLE 普通单拍 ---------------------------- */
static HSM_RET_T photo_single_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 触发 Snapshot；取 ISP YUV 编码 JPEG 写 SD；
             * 完成后由媒体线程投递 MSG_PHOTO_DONE */
        HWSLOT("PHOTO_SINGLE enter: snapshot");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        return HSM_HANDLED();

    default:
        /* MSG_PHOTO_DONE 由父状态统一处理 */
        return HSM_UNHANDLED();
    }
}

hsm_t photo_single_state = {
    .name = "PHOTO_SINGLE",
    .parent = &photo_group_state,
    .state_func = HSM_STATE_FUNC(photo_single_state_func),
};

/* --------------------------- PHOTO_DELAY 倒计时拍照 --------------------------- */
static HSM_RET_T photo_delay_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    static int countdown = 0; /* 仅派发线程访问，无并发 */

    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        countdown = ThumCam_HSM_GetDelayPhotoSeconds();
        HWSLOT("PHOTO_DELAY enter: countdown %ds", countdown);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        countdown = 0;
        return HSM_HANDLED();

    case MSG_DELAY_PHOTO_TICK:
        countdown--;
        if (countdown > 0)
        {
            /* TODO(业务层): GUI 显示剩余秒数 */
            HWSLOT("PHOTO_DELAY: %d ...", countdown);
            return HSM_HANDLED();
        }
        /* 倒计时结束：执行抓拍（同单拍），完成由 MSG_PHOTO_DONE 收口 */
        /* TODO(业务层): 触发 Snapshot 抓拍 */
        HWSLOT("PHOTO_DELAY: countdown done, snapshot");
        return HSM_TRAN(&photo_single_state);

    case MSG_PHOTO_SNAP:
    case MSG_PHOTO_DELAY_CANCEL:
        /* 倒计时期间再按快门/取消意图：取消抓拍，直接回预览 */
        HWSLOT("PHOTO_DELAY: canceled by user");
        return HSM_TRAN(&idle_preview_state);

        /* 倒计时期间不进屏保：屏保会挂起倒计时 tick，导致读秒停住。
         * 超时事件上浮到 WORKING 被丢弃，下一个周期会自动重新武装。 */

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t photo_delay_state = {
    .name = "PHOTO_DELAY",
    .parent = &photo_group_state,
    .state_func = HSM_STATE_FUNC(photo_delay_state_func),
};
