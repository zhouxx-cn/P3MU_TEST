/**
 * @file    ui_cam.h
 * @brief   UI 业务瘦控制器：意图发布（→ eventhub USH 域）+ 状态订阅（← eventhub 回执）。
 *
 * @details
 *  新事件架构（见 doc/UI和HSM通信架构.md）下 UI 不做业务决策：
 *   - 页面把用户操作翻译为"意图"经本控制器发布到 eventhub(0x08 USH 域)，
 *     状态机（HSM）是唯一裁决方；
 *   - 本控制器订阅 eventhub 回执（SYS_STATE_CHANGED / SYS_MODE_CHANGED /
 *     SYS_CFG_CHANGED / SYS_OP_REJECTED / MEDIA / STORAGE），翻译为 UI_EVT_BIZ
 *     经 ui_msgq 投回 UI 线程，驱动页面栈导航（页面 push/pop 由状态机状态回执
 *     决定）与状态栏/页面刷新；
 *   - 屏保/休眠期间不发布业务意图（按键只用于唤醒，由状态机处理原始按键）。
 */
#ifndef __UI_CAM_H__
#define __UI_CAM_H__

#include "ui_common.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief 初始化控制器：创建 eventhub 订阅者并广播初始模式。
 *  @note  在页面注册阶段（UI 线程）调用一次；须在 eventhub_app_init() 之后。 */
void ui_cam_init(void);

/* ==================== 意图发布（页面 → HSM） ====================
 * 全部为"发布即返回"，结果由 HSM 以事件回执驱动刷新；
 * 屏保/休眠态下调用直接丢弃并返回 UI_ERR_STATE。 */

/** 切换工作模式（arg1 = ui_work_mode_t，与 EVENTHUB_WORK_MODE_* 对齐） */
int ui_cam_intent_mode_select(ui_work_mode_t mode);

/** 页面返回（恢复进入回放/设置页前的拍摄模式） */
int ui_cam_intent_page_back(void);

/** 开始录像 @param submode 0 普通 / 1 延时 / 2 慢动作（EVENTHUB_REC_MODE_*） */
int ui_cam_intent_rec_start(int submode);

/** 停止录像 */
int ui_cam_intent_rec_stop(void);

/** 拍照单拍 */
int ui_cam_intent_photo_snap(void);

/** 倒计时拍照 @param seconds 秒（0 表示用已配置值） */
int ui_cam_intent_photo_delay(int seconds);

/** 取消倒计时拍照 */
int ui_cam_intent_photo_delay_cancel(void);

/** 回放翻页 */
int ui_cam_intent_pb_prev(void);
int ui_cam_intent_pb_next(void);

/** 回放删除文件 @param index 文件序号 */
int ui_cam_intent_pb_delete(int index);

/** USB 模式选择 @param mode 0 仅充电 / 1 UVC / 2 存储（EVENTHUB_USB_MODE_*） */
int ui_cam_intent_usb_mode_select(int mode);

/** 配置更新 @param cfg_id CFG_ID_ID_*；@param value 新值 */
int ui_cam_intent_cfg_update(int cfg_id, int value);

/** WiFi 开关意图（不走配置，即时生效；重启默认关闭） */
int ui_cam_intent_wifi_switch(int on);

/** 格式化 SD 卡意图（确认后发布，完成经 SYS_FORMAT_DONE 回执） */
int ui_cam_intent_format_sd(void);

/** 恢复出厂设置意图（确认后发布，完成经 SYS_FACTORY_DONE 回执） */
int ui_cam_intent_factory_reset(void);

/* ==================== 状态查询与回执（UI 线程） ==================== */

/** 当前工作模式（来自 SYS_MODE_CHANGED 回执，UI 线程内使用） */
ui_work_mode_t ui_cam_mode(void);

/** 进入回放/设置页前的拍摄模式（PAGE_BACK 意图参数用） */
ui_work_mode_t ui_cam_last_shoot_mode(void);

/** 是否正在录像/延时录制（来自 MEDIA 回执） */
int ui_cam_is_recording(void);

/**
 * @brief 周期性业务滴答：录制中累加时长并广播 UI_BIZ_REC_STATE 给状态栏。
 * @note  由预览页的 1Hz 定时器调用。
 */
void ui_cam_tick_1hz(void);

/**
 * @brief 业务回执分发（UI 线程）：更新内部状态缓存 + 驱动页面栈导航。
 * @note  由 ui_main 在 UI_EVT_BIZ 分发时最先调用（先于状态栏与页面）。
 */
void ui_cam_on_biz(const ui_evt_biz_t *biz);

#ifdef __cplusplus
}
#endif

#endif /* __UI_CAM_H__ */
