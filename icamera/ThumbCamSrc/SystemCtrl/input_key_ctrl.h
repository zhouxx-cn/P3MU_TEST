/**
 * @file    input_key_ctrl.h
 * @brief   物理按键输入控制：按键扫描 → 消抖/长按判定 → eventhub 发布
 *
 * 架构定位（见 doc/UI和HSM通信架构.md）：
 *   本模块是"按键事件源"，独立于 UI 与状态机。它只读硬件按键、消抖、
 *   判定长按，然后把原始按键事件（EVENTHUB_EV_KEY_PRESSED / KEY_RELEASED，
 *   0x02 KEY 域）发布到 eventhub，不感知任何下游消费者：
 *     - UI 订阅 KEY 事件喂 LVGL（焦点导航、弹窗拦截）；
 *     - 状态机经 hsm_event.c 桥接订阅（电源键语义 + 无 UI 上下文的唤醒）。
 *
 * 电源键长/短按语义在本模块内判定：
 *   - 普通键（UP/DOWN/OK）：按下沿立即发布 PRESSED(arg2=0)，保证 UI 即时响应；
 *   - 电源键：按下沿不发布，按住达长按阈值发布 PRESSED(arg2=1)；
 *     释放时若未达阈值补发 PRESSED(arg2=0)，保证"短按"语义准确（亮/熄屏）。
 */

#ifndef __INPUT_KEY_CTRL_H__
#define __INPUT_KEY_CTRL_H__

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化按键输入控制（创建扫描线程，开始向 eventhub 发布按键事件）
 * @return 0 成功，-1 失败（重复初始化 / 线程创建失败）
 * @note   须在 eventhub_app_init() 之后调用
 */
int input_key_ctrl_init(void);

/** @brief 停止扫描线程并释放资源（进程退出时调用） */
void input_key_ctrl_deinit(void);

#ifdef __cplusplus
}
#endif
#endif /* __INPUT_KEY_CTRL_H__ */
