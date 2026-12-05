/**
 * @file    hsm_event.h
 * @brief   网络事件(eventhub) → HSM 消息 桥接（HSM 自管理订阅者）
 *
 * NET 模块只抛 eventhub 事件，不感知 HSM。本桥接订阅网络事件，
 * 转投 ThumCam_HSM_PostEvent，由状态机做业务裁决。
 *
 * 归属 StateMachine：状态机自管理——ThumCam_HSM_Start() 内部创建订阅者并入队，
 * ThumCam_HSM_Stop() 内部注销；业务(Net/XrsCam)无需显式调用，也不必 include 本头。
 */

#ifndef __HSM_EVENT_H__
#define __HSM_EVENT_H__

#ifdef __cplusplus
extern "C"
{
#endif

/** 启动桥接（订阅网络事件）。由 ThumCam_HSM_Start() 内部调用（须在 eventhub_app_init 之后） */
int hsm_event_init(void);

/** 停止桥接（退订并销毁订阅者）。由 ThumCam_HSM_Stop() 内部调用 */
void hsm_event_uninit(void);

#ifdef __cplusplus
}
#endif
#endif /* __HSM_EVENT_H__ */