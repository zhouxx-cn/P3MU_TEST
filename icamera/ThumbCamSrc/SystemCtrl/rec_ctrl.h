/**
 * @file    rec_ctrl.h
 * @brief   录像控制门面：HiXuanyuan recordmng → CircleQueue 码流 → MP4 封装
 *
 * 架构定位：
 *   本模块是 recordmng 与 ThumbCam 的唯一缝合点：
 *     - 初始化时注入 MediaOps（getVideoInfo/startVenc/stopVenc ...），
 *       其中编码参数快照取自 XrsSdk（Xrs_Video_GetEncParam）；
 *     - 视频数据源不走 SDK 的 mapi VENC 回调：recordmng_source.c 已适配为
 *       CircleQueue 消费者（feed 线程取流 → SS_REC_WriteData）；
 *     - 编码启停仍由业务状态机控制（startVencCb/stopVencCb 空实现），
 *       录像只是 CircleQueue 的一个消费者，与预览共用同一路码流。
 *
 * 数据通路：
 *   VENC → xrssdk 取流线程 → PushFrame(帧头) → xrs_frame_to_cq → CircleQueue
 *        → recmng feed 线程（START_LATEST_IDR 起）→ 剥帧头 → SS_REC_WriteData
 *        → recorder_pro → MP4 muxer → SD 卡
 */

#ifndef __REC_CTRL_H__
#define __REC_CTRL_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化录像管理（SS_RECMNG_Init 注入 MediaOps + 注册 SDK 事件）
 * @return 0 成功，-1 失败（重复初始化 / SDK 初始化失败）
 * @note   须在 eventhub_app_init() 之后调用（SS_RECMNG_RegisterEvent 已为兼容空壳，
 *         SDK 事件由 eventhub_app_init 统一注册）；SD 未就绪时仍可初始化，任务启动
 *         失败由 rec_task_start 返回错误体现
 */
int rec_ctrl_init(void);

/**
 * @brief  启动一段录像任务（创建 task → start，产出 MP4 到录制目录）
 * @return 0 成功，-1 失败（未初始化 / 任务已存在 / SDK 返回错误）
 * @note   阶段 2 由 RShell 命令 recstart 驱动验证；阶段 4 接 HSM REC 状态。
 *         调用前须保证主码流编码已开启（否则 feed 线程等待首帧）
 */
int rec_task_start(void);

/**
 * @brief  停止当前录像任务（stop 同步封口 → destroy，文件落盘可播）
 * @return 0 成功，-1 失败（未初始化 / 无运行中任务 / SDK 返回错误）
 * @note   同步停止会等待封装封口完成（写盘慢时耗时数秒），勿在状态机
 *         回调中直接调用；拔卡等异常场景由 SDK 事件侧另行处理
 */
int rec_task_stop(void);

/**
 * @brief  查询当前是否有运行中的录像任务（线程安全；只读快照）
 * @return true 录像中 / false 空闲或未初始化
 * @note   供 param_apply 做 C 类参数"录像中拒绝"判断
 */
bool rec_ctrl_is_recording(void);

#ifdef __cplusplus
}
#endif
#endif /* __REC_CTRL_H__ */
