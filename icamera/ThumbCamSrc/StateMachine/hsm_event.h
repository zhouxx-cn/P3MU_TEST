/**
 * @file    hsm_event.h
 * @brief   eventhub → HSM 全量事件桥（HSM 自管理订阅者）
 *
 * 订阅 USH 用户意图 / KEY 原始按键 / 硬件告警 / MEDIA 完成事件，
 * 转投 ThumCam_HSM_PostEvent，由状态机做业务裁决（详见 hsm_event.c）。
 *
 * 归属 StateMachine：状态机自管理——ThumCam_HSM_Start() 内部创建订阅者并入队，
 * ThumCam_HSM_Stop() 内部注销；业务侧无需显式调用，也不必 include 本头。
 */

#ifndef __HSM_EVENT_H__
#define __HSM_EVENT_H__

#ifdef __cplusplus
extern "C"
{
#endif

/** 订阅事件 */
int hsm_event_init(void);

/** 退订事件 */
void hsm_event_uninit(void);

#ifdef __cplusplus
}
#endif
#endif /* __HSM_EVENT_H__ */