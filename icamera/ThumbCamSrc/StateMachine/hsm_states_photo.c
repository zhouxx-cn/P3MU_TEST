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
 * PHOTO_GROUP 拍照父状态：组本身 = 拍完/取消后的"拍照模式页"（停组待机），
 * 叶子 = 抓拍执行中；跨域进出才触发组 ENTRY/EXIT（祖先不重 ENTRY，见 hsm.c）
 * ================================================================================== */
static HSM_RET_T photo_group_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    int is_page = (me->current == &photo_group_state); /* 停组=拍照模式页；叶子态=抓拍中 */

    switch (e->sig)
    {
    case HSM_ENTRY_SIG:
        /* TODO(业务层): 初始化 JPEG 抓拍资源 */
        HSM_INFO("PHOTO_GROUP enter");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        /* TODO(业务层): 释放抓拍临时资源 */
        HSM_INFO("PHOTO_GROUP exit");
        return HSM_HANDLED();

    case MSG_PHOTO_SNAP:
        /* 拍照模式页（停组态）按快门 → 单拍页进入即拍；抓拍中拒绝 */
        if (!is_page)
        {
            HSM_INFO("PHOTO_GROUP: snap rejected while shooting");
            return hsm_reject(EVENTHUB_EV_USH_PHOTO_SNAP, "shooting");
        }
        return HSM_TRAN(&photo_single_state);

    case MSG_PHOTO_DELAY:
        /* 拍照模式页发起倒计时（param = 秒，0 用已配置值）；抓拍中拒绝 */
        if (!is_page)
        {
            HSM_INFO("PHOTO_GROUP: photo_delay rejected while shooting");
            return hsm_reject(EVENTHUB_EV_USH_PHOTO_DELAY, "shooting");
        }
        if (hsm_int_param(e->param) > 0)
        {
            ThumCam_HSM_SetDelayPhotoSeconds(hsm_int_param(e->param));
        }
        return HSM_TRAN(&photo_delay_state);

    case MSG_MODE_SELECT:
        /* 模式选择 = 切"模式页"，不执行动作：拍照→留本组待机换角标；
             * 录像族（普通/延时/慢动作）→录像组待机；回放/设置→页面。
             * 抓拍/倒计时中一律拒绝 */
        if (!is_page)
        {
            HSM_INFO("PHOTO_GROUP: mode_select rejected while shooting");
            return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "shooting");
        }
        int sel_mode = hsm_int_param(e->param);
        switch ((thumcam_work_mode_e)sel_mode)
        {
        case THUMCAM_MODE_PHOTO:
            /* 已在拍照组待机：只换工作模式角标 */
            hsm_set_work_mode(THUMCAM_MODE_PHOTO);
            return HSM_HANDLED();
        case THUMCAM_MODE_RECORD:
        case THUMCAM_MODE_TIMELAPSE:
        case THUMCAM_MODE_SLOW:
            hsm_set_work_mode((thumcam_work_mode_e)sel_mode);
            return HSM_TRAN(&rec_group_state);
        case THUMCAM_MODE_PLAYBACK:
            hsm_set_work_mode(THUMCAM_MODE_PLAYBACK);
            return HSM_TRAN(&playback_state);
        case THUMCAM_MODE_SETTING:
            hsm_set_work_mode(THUMCAM_MODE_SETTING);
            return HSM_TRAN(&setting_menu_state);
        default:
            HSM_WARN("PHOTO_GROUP: bad mode %d", sel_mode);
            return hsm_reject(EVENTHUB_EV_USH_MODE_SELECT, "bad mode");
        }

    case MSG_PAGE_BACK:
        /* 返回拍摄模式（param = UI 记录的进入前拍摄模式）：拍照→拍照组待机，
             * 录像族（普通/延时/慢动作）→录像组待机 */
        return HSM_TRAN(hsm_page_back_target(hsm_int_param(e->param)));

    case MSG_SD_REMOVE:
        /* 拍照依赖 SD 卡写文件：拔卡时交 SYS_WORKING 统一处理 */
        return HSM_UNHANDLED();

    case MSG_SLEEP_TIMEOUT:
        /* 拍照中（抓拍/倒计时）拒绝休眠（上浮 WORKING 丢弃）；
             * 拍照模式页（停组待机）非工作状态，允许休眠 */
        if (!is_page)
        {
            return HSM_UNHANDLED();
        }
        return HSM_TRAN(&sys_sleep_state);

    case HSM_INIT_SIG:
        /* 结构组对 INIT 返回 UNHANDLED 即"停组待机"（不设默认子状态下钻） */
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
        /* 进入即拍（模式切换/倒计时完成/拍照模式页按快门入口）；
             * TODO(业务层): 触发 Snapshot，取 ISP YUV 编码 JPEG 写 SD，
             * 完成后由媒体线程投递 MSG_PHOTO_DONE */
        HSM_INFO("PHOTO_SINGLE enter: snapshot");
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        return HSM_HANDLED();

        /* 抓拍中 SNAP/MODE_SELECT 不在叶子处理：上浮 PHOTO_GROUP 统一拒绝 */

    case MSG_PHOTO_DONE:
        /* 抓拍完成：收尾后回组作拍照模式页（组保持激活不重 ENTRY） */
        HSM_INFO("PHOTO_SINGLE: done, back to photo page");
        return HSM_TRAN(&photo_group_state);

    default:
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
        HSM_INFO("PHOTO_DELAY enter: countdown %ds", countdown);
        return HSM_HANDLED();

    case HSM_EXIT_SIG:
        countdown = 0;
        return HSM_HANDLED();

    case MSG_DELAY_PHOTO_TICK:
        countdown--;
        if (countdown > 0)
        {
            /* TODO(业务层): GUI 显示剩余秒数 */
            HSM_INFO("PHOTO_DELAY: %d ...", countdown);
            return HSM_HANDLED();
        }
        /* 倒计时结束：执行抓拍（同单拍），完成由 MSG_PHOTO_DONE 收口 */
        /* TODO(业务层): 触发 Snapshot 抓拍 */
        HSM_INFO("PHOTO_DELAY: countdown done, snapshot");
        return HSM_TRAN(&photo_single_state);

    case MSG_PHOTO_SNAP:
    case MSG_PHOTO_DELAY_CANCEL:
        /* 取消当前倒计时：收尾回组作拍照模式页（组保持激活不重 ENTRY）；
             * 重新倒计时由 UI 再发 MSG_PHOTO_DELAY（PHOTO_GROUP 分派） */
        countdown = 0;
        HSM_INFO("PHOTO_DELAY: canceled, back to photo page");
        return HSM_TRAN(&photo_group_state);

        /* 倒计时中 MODE_SELECT 不在叶子处理：上浮 PHOTO_GROUP 统一拒绝 */

    case MSG_SAVER_TIMEOUT:
        /* 倒计时期间允许息屏（上浮 WORKING 置 screen_off 信号）：
             * 屏保是信号不是状态，tick 推送只看当前状态不看背光，读秒不冻结 */
        return HSM_UNHANDLED();

    default:
        return HSM_UNHANDLED();
    }
}

hsm_t photo_delay_state = {
    .name = "PHOTO_DELAY",
    .parent = &photo_group_state,
    .state_func = HSM_STATE_FUNC(photo_delay_state_func),
};
