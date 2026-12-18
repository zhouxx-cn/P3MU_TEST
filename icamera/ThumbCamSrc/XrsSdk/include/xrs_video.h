/**
 * @file xrs_video.h
 * @brief xrssdk 视频模块对外接口
 *
 * 职责：
 *  - 主码流：VI -> VPSS -> VENC(H264/H265)，按需启停，编码帧推送码流缓冲区；
 *  - 子码流：VI -> VPSS(缩放到屏幕分辨率)，不编码
 *    xrs_media 的 Xrs_Media_GetSubFrame/ReleaseSubFrame 拉取 NV12 供 UI 预览。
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
 * @brief 获取子码流尺寸
 * @param pwWidth 输出参数，宽（像素）
 * @param phHeight 输出参数，高（像素）
 * @return XRS_OK 成功，其他为错误码
 * @note  供 UI 层做布局用，默认 240x320。
 *        子码流取帧由业务侧经 xrs_media 的 Xrs_Media_GetSubFrame 拉取。
 */
int32_t Xrs_Video_GetSubStreamSize(uint32_t *pwWidth, uint32_t *phHeight);

/**
 * @brief 主码流编码参数结构（录像/封装侧只读快照）
 */
typedef struct
{
    int32_t s32Codec;   /* 编码格式，XRS_VIDEO_CODEC_E */
    uint32_t u32Width;  /* 宽（像素） */
    uint32_t u32Height; /* 高（像素） */
    uint32_t u32Fps;    /* 目标帧率 */
    uint32_t u32Kbps;   /* 目标码率（kbps） */
    uint32_t u32Gop;    /* I 帧间隔（帧数） */
} XRS_VIDEO_ENC_PARAM_S;

/**
 * @brief 查询主码流当前编码参数
 * @param pstParam 输出参数，编码参数快照
 * @return XRS_OK 成功，其他为错误码
 * @note  供录像模块建 MP4 轨时取真值（getVideoInfoCb 数据源）；
 *        返回的是查询瞬间的参数副本，与实际 VENC 属性的一致性由
 *        「参数设置须在 StartEncode 前、录像启动前完成」的调用时序保证。
 */
int32_t Xrs_Video_GetEncParam(XRS_VIDEO_ENC_PARAM_S *pstParam);

/* 分辨率档位（Edvr.cfg [VIDEO] ResGear 唯一事实源，映射表在本模块；帧率独立配置） */
#define XRS_VIDEO_GEAR_MAX (2) /* 档位上标（含）：0=1296P 1=1920P 2=720P */

/**
 * @brief 按档位设置主码流分辨率（查表展开，帧率不联动）
 * @param s32Gear 档位 0..XRS_VIDEO_GEAR_MAX
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Video_SetResolutionGear(int32_t s32Gear);

/**
 * @brief 查询档位分辨率（配置加载时展开 W/H 用，不依赖模块 init）
 * @param s32Gear 档位 0..XRS_VIDEO_GEAR_MAX
 * @param pu32Width/pu32Height 输出，可为 NULL
 * @return XRS_OK 成功，XRS_ERR_PARAM 档位非法
 */
int32_t Xrs_Video_GetGearAttr(int32_t s32Gear, uint32_t *pu32Width, uint32_t *pu32Height);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_VIDEO_H_ */
