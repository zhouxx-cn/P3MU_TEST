/**
 * @file xrs_type.h
 * @brief xrssdk 公共类型定义
 *
 * 对外暴露的基础数据类型、错误码、枚举与帧头结构。
 * 本文件只依赖标准 C 头，可被 C/C++ 模块安全引用。
 */
#ifndef __XRS_TYPE_H_
#define __XRS_TYPE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 错误码基址
 * @note 沿用项目「模块错误码基址」约定（CircleQueue 使用 19000）
 */
#define XRS_ERR_BASE (20000)

#define XRS_OK (XRS_ERR_BASE + 0)               /* 成功 */
#define XRS_ERR_PARAM (XRS_ERR_BASE + 1)        /* 参数错误 */
#define XRS_ERR_NOT_INIT (XRS_ERR_BASE + 2)     /* 模块未初始化 */
#define XRS_ERR_ALREADY_INIT (XRS_ERR_BASE + 3) /* 模块已初始化 */
#define XRS_ERR_IO (XRS_ERR_BASE + 4)           /* 设备/文件操作失败 */
#define XRS_ERR_NOMEM (XRS_ERR_BASE + 5)        /* 内存不足 */
#define XRS_ERR_TIMEOUT (XRS_ERR_BASE + 6)      /* 操作超时 */
#define XRS_ERR_STATE (XRS_ERR_BASE + 7)        /* 状态不允许该操作 */
#define XRS_ERR_UNSUPPORT (XRS_ERR_BASE + 8)    /* 功能不支持 */
#define XRS_ERR_INTERNAL (XRS_ERR_BASE + 9)     /* 内部错误 */

/**
 * @brief 内部接口标记
 * @note 标记为模块内部使用，不导出为公共符号，避免上层误用
 */
#if defined(__GNUC__)
#define XRS_INTERNAL __attribute__((visibility("hidden")))
#else
#define XRS_INTERNAL
#endif

/**
 * @brief 视频编码格式
 */
typedef enum
{
    XRS_VIDEO_CODEC_H264 = 0, /* H.264 */
    XRS_VIDEO_CODEC_H265 = 1, /* H.265（默认） */
} XRS_VIDEO_CODEC_E;

/**
 * @brief 音频编码格式
 */
typedef enum
{
    XRS_AUDIO_CODEC_G711U = 0, /* G711U（默认） */
    XRS_AUDIO_CODEC_G711A = 1, /* G711A */
    XRS_AUDIO_CODEC_AAC = 2,   /* AAC */
} XRS_AUDIO_CODEC_E;

/**
 * @brief 摄像头防频闪模式
 */
typedef enum
{
    XRS_ANTIFLICKER_OFF = 0,  /* 关闭 */
    XRS_ANTIFLICKER_50HZ = 1, /* 50Hz */
    XRS_ANTIFLICKER_60HZ = 2, /* 60Hz */
} XRS_ANTIFLICKER_E;

/**
 * @brief 白平衡模式
 */
typedef enum
{
    XRS_WB_AUTO = 0,   /* 自动 */
    XRS_WB_MANUAL = 1, /* 手动 */
} XRS_WB_E;

/**
 * @brief 图像镜像翻转模式
 */
typedef enum
{
    XRS_MIRROR_NONE = 0,  /* 不翻转 */
    XRS_MIRROR_HORIZ = 1, /* 水平翻转 */
    XRS_MIRROR_VERT = 2,  /* 垂直翻转 */
} XRS_MIRROR_E;

/**
 * @brief 码流帧类型
 * @note 与 CircleQueue 对外的 CQ_FRAME_TYPE_* 保持一致的语义
 */
typedef enum
{
    XRS_FRAME_TYPE_ERROR = 0x00,
    XRS_FRAME_TYPE_MAIN_I = 0x01, /* 主码流 I 帧（含 SPS/PPS/VPS） */
    XRS_FRAME_TYPE_MAIN_P = 0x02, /* 主码流 P 帧 */
    XRS_FRAME_TYPE_AUDIO = 0x08,  /* 音频帧 */
} XRS_FRAME_TYPE_E;

/**
 * @brief 码流索引（单队列内区分音视频）
 */
typedef enum
{
    XRS_STREAM_MAIN = 0,  /* 主码流（视频） */
    XRS_STREAM_AUDIO = 1, /* 音频 */
} XRS_STREAM_E;

/**
 * @brief 音视频帧头
 *
 * 布局与 modules/REC/include/common.h 的 H264DATAPACKETHEADER 完全一致（28 字节 packed），
 * 录像模块可直接解析。
 */
typedef struct xrsFRAME_HEAD_S
{
    unsigned int DataPacketStartCode; /* 固定 0xB7010000 */
    unsigned int FrameNo;             /* 音视频各自独立编号 */
    unsigned char FrameType;          /* 取值见 XRS_FRAME_TYPE_E */
    unsigned char byLoadType;         /* 负载类型：H264=0x00 H265=0x04 G711A=0x01 G711U=0x02 */
    unsigned int ShowTime;            /* 相对上一帧的时间偏差，单位 90KHz，末位或 1 */
    unsigned long u32RealTimeSec;     /* 绝对时间戳-秒 */
    unsigned long u32RealTimeUSec;    /* 绝对时间戳-微秒 */
    unsigned short uReserved;         /* 保留 */
    unsigned int nOverloadLen;        /* 负载数据长度（字节） */
} __attribute__((packed)) XRS_FRAME_HEAD_S;

#ifdef __cplusplus
}
#endif

#endif /* __XRS_TYPE_H_ */
