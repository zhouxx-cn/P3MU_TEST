/**
 * @file xrs_config.h
 * @brief xrssdk 配置模块内部接口
 *
 * 从模块内部固定路径的 ini 文件读取配置，向上层提供「取参数」语义。
 * 预留配置后端适配接口，后续若切换 PAR 仅需替换本模块实现。
 */
#ifndef __XRS_CONFIG_H_
#define __XRS_CONFIG_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** 视频配置 */
typedef struct xrsCONFIG_VIDEO_S
{
    uint32_t u32MainWidth;       /* 主码流宽 */
    uint32_t u32MainHeight;      /* 主码流高 */
    uint32_t u32MainFps;         /* 主码流帧率 */
    uint32_t u32MainBitrateKbps; /* 主码流码率（kbps） */
    uint32_t u32MainGop;         /* 主码流 GOP（帧） */
    int32_t s32MainCodec;        /* 主码流编码格式，XRS_VIDEO_CODEC_E */
    uint32_t u32SubWidth;        /* 子码流宽 */
    uint32_t u32SubHeight;       /* 子码流高 */
} XRS_CONFIG_VIDEO_S;

/** 音频配置 */
typedef struct xrsCONFIG_AUDIO_S
{
    int32_t s32Codec;       /* 音频编码格式，XRS_AUDIO_CODEC_E */
    uint32_t u32SampleRate; /* 采样率（Hz） */
    int32_t s32Volume;      /* 音量（0~100） */
} XRS_CONFIG_AUDIO_S;

/** 抓拍配置 */
typedef struct xrsCONFIG_SNAPSHOT_S
{
    uint32_t u32JpegQuality; /* JPEG 质量（1~100） */
} XRS_CONFIG_SNAPSHOT_S;

/** OSD 配置 */
typedef struct xrsCONFIG_OSD_S
{
    int32_t s32WatermarkEnable; /* 水印开关 */
    int32_t s32TimeStampEnable; /* 时间戳开关 */
    char szWatermark[64];       /* 水印文字 */
} XRS_CONFIG_OSD_S;

/** 全量配置 */
typedef struct xrsCONFIG_S
{
    XRS_CONFIG_VIDEO_S stVideo;
    XRS_CONFIG_AUDIO_S stAudio;
    XRS_CONFIG_SNAPSHOT_S stSnapshot;
    XRS_CONFIG_OSD_S stOsd;
} XRS_CONFIG_S;

/**
 * @brief 读取配置
 *
 * 从内部固定路径的 ini 文件加载配置，失败时使用内置默认值。
 *
 * @param pstConfig 输出参数，配置结构体
 * @return XRS_OK 成功（文件不存在时返回默认值且仍为 XRS_OK）
 */
int32_t XRS_INTERNAL Xrs_Config_Load(XRS_CONFIG_S *pstConfig);

/**
 * @brief 获取当前配置
 * @param pstConfig 输出参数，配置结构体
 * @return XRS_OK 成功，其他为错误码
 * @note  未调用 Xrs_Config_Load 前返回内置默认值。
 */
int32_t XRS_INTERNAL Xrs_Config_Get(XRS_CONFIG_S *pstConfig);

/**
 * @brief 填充内置默认配置
 * @param pstConfig 输出参数，配置结构体
 * @return XRS_OK 成功
 */
int32_t XRS_INTERNAL Xrs_Config_SetDefault(XRS_CONFIG_S *pstConfig);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_CONFIG_H_ */
