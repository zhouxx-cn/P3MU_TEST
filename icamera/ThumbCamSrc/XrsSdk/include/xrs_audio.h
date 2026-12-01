/**
 * @file xrs_audio.h
 * @brief xrssdk 音频模块对外接口
 *
 * 职责：AI -> AENC(G711U) -> 码流缓冲区（与主码流共队列）。
 */
#ifndef __XRS_AUDIO_H_
#define __XRS_AUDIO_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 设置音频编码格式
 * @param eCodec G711U / G711A / AAC
 * @return XRS_OK 成功，其他为错误码
 * @note  默认 G711U；需在 Xrs_Audio_Start 之前调用。
 */
int32_t Xrs_Audio_SetCodec(XRS_AUDIO_CODEC_E eCodec);

/**
 * @brief 启动音频采集与编码
 *
 * 启动 AI 与 AENC 通道，编码后的音频帧推送至码流缓冲区。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  状态机在录像态调用。
 */
int32_t Xrs_Audio_Start(void);

/**
 * @brief 停止音频采集与编码
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Audio_Stop(void);

/**
 * @brief 设置录音音量
 * @param s32Volume 音量（0~100）
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Audio_SetVolume(int32_t s32Volume);

/**
 * @brief 获取录音音量
 * @param ps32Volume 输出参数，音量（0~100）
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Audio_GetVolume(int32_t *ps32Volume);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_AUDIO_H_ */
