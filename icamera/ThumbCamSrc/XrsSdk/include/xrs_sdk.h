/**
 * @file xrs_sdk.h
 * @brief xrssdk 对外总入口
 *
 * xrssdk 是拇指相机产品的媒体/硬件抽象层，对接公司基线 SDK（底层封装海思）。
 * 模块只做媒体能力，不涉及 UI / LVGL / 状态机 / 录像封装。
 *
 * 使用流程：
 * @code
 *   // 系统启动
 *   Xrs_Sdk_Init();
 *
 *   // 录像态：开启主码流编码（状态机调用）
 *   Xrs_Video_StartEncode();
 *
 *   // 停止录像：先停取流，再停编码
 *   Xrs_Video_StopEncode();
 *
 *   // 系统退出
 *   Xrs_Sdk_DeInit();
 * @endcode
 */
#ifndef __XRS_SDK_H_
#define __XRS_SDK_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 初始化 xrssdk 模块
 *
 * 完成以下动作：
 *  1. 从模块内部固定路径的 ini 文件读取配置；
 *  2. 初始化码流组帧模块（不依赖任何外部队列库）；
 *  3. 初始化板级硬件（IR-Cut / LED / 温度 / 充电）；
 *  4. 初始化各业务模块的状态。
 *
 * 注意：VI / VPSS / VENC 通路不在 Init 中建立，
 *       由 Xrs_Video_StartEncode / StartSubStream 按当前参数按需建立。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  重复调用返回 XRS_ERR_ALREADY_INIT；
 *        初始化失败时按逆序完整回滚，不会残留半初始化状态。
 */
int32_t Xrs_Sdk_Init(void);

/**
 * @brief 反初始化 xrssdk 模块
 *
 * 逆序释放所有资源：停止通道 -> 停止线程 -> 销毁队列 -> 反初始化基线 -> 释放配置。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  调用前需确保生产者（编码器）已停止写入。
 */
int32_t Xrs_Sdk_DeInit(void);

/**
 * @brief 查询模块是否已初始化
 * @return 1 已初始化，0 未初始化
 */
int32_t Xrs_Sdk_IsInited(void);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_SDK_H_ */
