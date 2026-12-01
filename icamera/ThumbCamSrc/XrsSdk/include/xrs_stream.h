/**
 * @file xrs_stream.h
 * @brief xrssdk 码流组帧模块内部接口
 *
 * 职责：
 *  - 组装自定义帧头 H264DATAPACKETHEADER（布局与 modules/REC 的定义一致）；
 *  - 通过上层注册的帧输出回调，把音视频帧交给消费方（如 CircleQueue）。
 *
 * 依赖约束：
 *  - 本模块**不依赖 CircleQueue**，也不持有任何队列句柄；
 *  - 谁消费码流，谁在初始化时把自己的生产者函数注册进来。
 */
#ifndef __XRS_STREAM_H__
#define __XRS_STREAM_H__

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 帧输出回调（由消费方实现，如 CircleQueue 生产者）
 *
 * @param pData        已带帧头的完整帧数据（帧头 + 负载）
 * @param s32Len       数据总长度（字节）
 * @param s32Stream    码流索引，XRS_STREAM_E
 * @param s32FrameType 帧类型，XRS_FRAME_TYPE_E
 * @param s64Timestamp 时间戳，unix 微秒
 * @param pUser        用户上下文
 * @return 0 成功，其他表示消费方拒收（本帧被丢弃，不影响后续帧）
 * @note  回调在基线取流线程中执行，实现应尽量短；数据仅在回调期间有效，
 *        需要保留必须自行拷贝。
 */
typedef int32_t (*XRS_STREAM_SINK_CB)(const uint8_t *pData, int32_t s32Len, int32_t s32Stream, int32_t s32FrameType,
                                      int64_t s64Timestamp, void *pUser);

/**
 * @brief 初始化码流组帧模块
 * @return XRS_OK 成功，其他为错误码
 * @note  未注册帧输出回调时仍然可以初始化，帧会被丢弃。
 */
int32_t XRS_INTERNAL Xrs_Stream_Init(void);

/**
 * @brief 反初始化码流组帧模块
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Stream_DeInit(void);

/**
 * @brief 注册帧输出回调（消费方如 CircleQueue 在启动时调用）
 *
 * @param pfnSink 回调函数，传 NULL 表示注销
 * @param pUser   回调上下文
 * @return XRS_OK 成功，其他为错误码
 * @note  可重复注册覆盖；注销后帧直接被丢弃。
 */
int32_t XRS_INTERNAL Xrs_Stream_RegisterSink(XRS_STREAM_SINK_CB pfnSink, void *pUser);

/**
 * @brief 推送一帧视频码流
 *
 * @param pData      视频码流数据（真实数据，不含任何额外帧头）
 * @param s32DataLen 数据长度（字节）
 * @param bIsIFrame  是否为 I 帧
 * @param u32Sec     时间戳-秒
 * @param u32Usec    时间戳-微秒
 * @return XRS_OK 成功，其他为错误码
 * @note  本函数内部把数据拷入静态缓冲并附加帧头，调用方缓冲区所有权不变。
 */
int32_t XRS_INTERNAL Xrs_Stream_PushVideo(const uint8_t *pData, int32_t s32DataLen, int32_t bIsIFrame, uint32_t u32Sec,
                                          uint32_t u32Usec);

/**
 * @brief 推送一帧音频码流
 *
 * @param pData      音频码流数据（真实数据，不含任何额外帧头）
 * @param s32DataLen 数据长度（字节）
 * @param u32Sec     时间戳-秒
 * @param u32Usec    时间戳-微秒
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Stream_PushAudio(const uint8_t *pData, int32_t s32DataLen, uint32_t u32Sec, uint32_t u32Usec);

/**
 * @brief 设置当前视频编码格式
 * @param s32Codec XRS_VIDEO_CODEC_E
 * @return XRS_OK 成功
 */
int32_t XRS_INTERNAL Xrs_Stream_SetVideoCodec(int32_t s32Codec);

/**
 * @brief 设置当前音频编码格式
 * @param s32Codec XRS_AUDIO_CODEC_E
 * @return XRS_OK 成功
 */
int32_t XRS_INTERNAL Xrs_Stream_SetAudioCodec(int32_t s32Codec);

/**
 * @brief 重置帧序号与时间戳基线（编码重启时调用）
 * @return XRS_OK 成功
 * @note  不重置已注册的帧输出回调。
 */
int32_t XRS_INTERNAL Xrs_Stream_Reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_STREAM_H__ */
