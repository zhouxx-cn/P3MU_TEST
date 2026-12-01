/**
 * @file xrs_video.h
 * @brief xrssdk 视频模块对外接口
 *
 * 职责：
 *  - 主码流：VI -> VPSS -> VENC(H264/H265)，按需启停，编码帧推送码流缓冲区；
 *  - 子码流：VI -> VPSS(缩放到屏幕分辨率)，不编码，供 UI 实时预览取帧。
 */
#ifndef __XRS_VIDEO_H_
#define __XRS_VIDEO_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 开启主码流编码
 *
 * 启动 VENC 主码流通道并开始向码流缓冲区推送数据。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  主码流是**按需编码**：仅录像态调用。
 *        停止编码不会清空缓冲区，录像模块仍可读完残留帧。
 */
int32_t Xrs_Video_StartEncode(void);

/**
 * @brief 停止主码流编码
 *
 * 停止 VENC 主码流通道，不再向码流缓冲区推送数据。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  **不���清空缓冲区**，录像模块仍可读完已入队的残留帧；
 *        状态机须保证「先停录像取流，再停编码」。
 */
int32_t Xrs_Video_StopEncode(void);

/**
 * @brief 设置主码流编码格式
 * @param eCodec H264 / H265
 * @return XRS_OK 成功，其他为错误码
 * @note  默认 H265；需在 Xrs_Video_StartEncode 之前调用。
 */
int32_t Xrs_Video_SetEncodeCodec(XRS_VIDEO_CODEC_E eCodec);

/**
 * @brief 设置主码流分辨率
 * @param wWidth 宽（像素）
 * @param hHeight 高（像素）
 * @return XRS_OK 成功，其他为错误码
 * @note  默认 2304x1296；需在 Xrs_Video_StartEncode 之前调用。
 */
int32_t Xrs_Video_SetResolution(uint32_t wWidth, uint32_t hHeight);

/**
 * @brief 设置主码流码率
 * @param kbps 码率（kbps）
 * @return XRS_OK 成功，其他为错误码
 * @note  默认 4096 kbps；需在 Xrs_Video_StartEncode 之前调用。
 */
int32_t Xrs_Video_SetBitrate(uint32_t kbps);

/**
 * @brief 设置主码流帧率
 * @param fps 帧率（30 / 25 等）
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Video_SetFrameRate(uint32_t fps);

/**
 * @brief 设置主码流 GOP（I 帧间隔）
 * @param gop GOP 帧数
 * @return XRS_OK 成功，其他为错误码
 * @note  GOP 直接影响预录制回溯精度，默认 50 帧。
 */
int32_t Xrs_Video_SetGop(uint32_t gop);

/**
 * @brief 子码流预览帧回调
 *
 * 子码流不编码、不进码流缓冲区，由独立线程从 VPSS 拉取后通过本回调交给 UI。
 *
 * @param pData    NV12 数据指针，**仅在回调期间有效**，回调返回后即被回收
 * @param u32Len   数据长度（字节）
 * @param u32Width 帧宽
 * @param u32Height 帧高
 * @param pUser    用户上下文
 * @note  UI 若需在回调之外使用该帧，必须自行拷贝；回调实现应尽量简短，避免阻塞取帧线程。
 */
typedef void (*Xrs_VideoFrameCallback)(const uint8_t *pData, uint32_t u32Len, uint32_t u32Width, uint32_t u32Height,
                                       void *pUser);

/**
 * @brief 启动子码流（UI 预览用）
 *
 * 启用 VPSS 子通道并创建取帧线程，子码流 NV12 数据通过 pfnCb 回调交付。
 *
 * @param pfnCb 帧回调，不允许为 NULL
 * @param pUser 回调上下文，可为 NULL
 * @return XRS_OK 成功，其他为错误码
 * @note  子码流**不编码、不进入码流缓冲区**；
 *        已启动时重复调用直接返回 XRS_OK（不更换回调），需先 Stop 再以新回调 Start。
 */
int32_t Xrs_Video_StartSubStream(Xrs_VideoFrameCallback pfnCb, void *pUser);

/**
 * @brief 停止子码流
 * @return XRS_OK 成功，其他为错误码
 * @note  内部会 join 取帧线程，返回后不会再触发回调。
 */
int32_t Xrs_Video_StopSubStream(void);

/**
 * @brief 获取子码流尺寸
 * @param pwWidth 输出参数，宽（像素）
 * @param phHeight 输出参数，高（像素）
 * @return XRS_OK 成功，其他为错误码
 * @note  供 UI 层做布局用，默认 240x320。
 */
int32_t Xrs_Video_GetSubStreamSize(uint32_t *pwWidth, uint32_t *phHeight);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_VIDEO_H_ */
