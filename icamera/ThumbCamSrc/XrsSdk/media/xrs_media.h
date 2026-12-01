/**
 * @file xrs_media.h
 * @brief xrssdk 媒体硬件初始化（VI / VPSS / VENC）
 *
 * 职责边界：
 *  - 只做**硬件通路的建立与销毁**，不含业务语义、不含参数策略；
 *  - 参数由 video 模块决定并传入，本模块不读 ini、不做默认值判断；
 *  - VPSS 组与主/子通道是共享硬件资源，由本模块统一创建，
 *    video（主/子码流）与 snapshot（抓拍）共同使用，避免重复初始化。
 *
 * 与 halmod 的区别：
 *  - media：视频采集/处理/编码通路（VI/VPSS/VENC）
 *  - halmod：板级硬件（IR-Cut/LED/电池/温度/看门狗等）
 */
#ifndef __XRS_MEDIA_H__
#define __XRS_MEDIA_H__

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** VPSS 组号（单 sensor 方案固定为 0） */
#define XRS_VPSS_GRP_ID (0)
/** 主码流 VPSS 通道：全分辨率，供 VENC 绑定 */
#define XRS_VPSS_MAIN_CHN (0)
/** 子码流 VPSS 通道：缩放到屏幕分辨率，拉模式取帧 */
#define XRS_VPSS_SUB_CHN (1)
/** 抓拍 VPSS 通道：全分辨率，抓拍时临时开关 */
#define XRS_VPSS_SNAP_CHN (2)

/** 主码流 VENC 通道号 */
#define XRS_VENC_MAIN_CHN (0)

/**
 * @brief 媒体通路硬件参数
 * @note  全部由调用方（video 模块）填充，本模块不使用任何隐含默认值。
 */
typedef struct xrsMEDIA_CONF_S
{
    uint32_t u32MainWidth;  /* 主码流宽 */
    uint32_t u32MainHeight; /* 主码流高 */
    uint32_t u32SubWidth;   /* 子码流宽 */
    uint32_t u32SubHeight;  /* 子码流高 */
    int32_t s32Codec;       /* 主码流编码格式，XRS_VIDEO_CODEC_E */
    uint32_t u32Kbps;       /* 主码流码率（kbps） */
    uint32_t u32Gop;        /* 主码流 GOP（帧） */
} XRS_MEDIA_CONF_S;

/**
 * @brief 建立 VI -> VPSS(主/子) 通路
 *
 * 只创建采集与处理通路，不创建 VENC 通道（编码通道按需启停）。
 *
 * @param pstConf 硬件参数，不允许为 NULL
 * @return XRS_OK 成功，其他为错误码
 * @note  失败时按逆序回滚已建立的资源。
 */
int32_t XRS_INTERNAL Xrs_Media_Open(const XRS_MEDIA_CONF_S *pstConf);

/**
 * @brief 销毁 VI / VPSS / VENC 全部通路
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Media_Close(void);

/**
 * @brief 查询媒体通路是否已建立
 * @return 1 已建立，0 未建立
 */
int32_t XRS_INTERNAL Xrs_Media_IsOpened(void);

/**
 * @brief 主码流 VENC 编码参数（可运行时修改）
 */
typedef struct xrsMEDIA_ENC_S
{
    int32_t s32Codec;   /* 编码格式，XRS_VIDEO_CODEC_E */
    uint32_t u32Width;  /* 编码宽 */
    uint32_t u32Height; /* 编码高 */
    uint32_t u32Fps;    /* 编码帧率 */
    uint32_t u32Kbps;   /* 码率（kbps） */
    uint32_t u32Gop;    /* GOP（帧） */
} XRS_MEDIA_ENC_S;

/**
 * @brief 开启主码流编码通道（打开 -> 绑定 -> 启动）
 * @param pstEnc 编码参数，不允许为 NULL
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Media_StartMainEncode(const XRS_MEDIA_ENC_S *pstEnc);

/**
 * @brief 停止并关闭主码流编码通道
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Media_StopMainEncode(void);

/**
 * @brief 运行时修改主码流编码参数（编码中也可生效）
 *
 * 分辨率/格式变更需要重建编码通道；码率/GOP/帧率可热更新。
 *
 * @param pstEnc 新编码参数
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Media_UpdateMainEncode(const XRS_MEDIA_ENC_S *pstEnc);

/**
 * @brief 取一帧子码流 NV12 数据
 *
 * @param ppData    输出参数，NV12 数据指针（基线内部缓冲）
 * @param pu32Len   输出参数，数据长度
 * @param pu32W     输出参数，帧宽
 * @param pu32H     输出参数，帧高
 * @param s32TimeoutMs 超时（毫秒）
 * @return XRS_OK 成功；XRS_ERR_TIMEOUT 本次无帧；其他错误
 * @note  成功后**必须**调用 Xrs_Media_ReleaseSubFrame 释放，否则通道会阻塞。
 */
int32_t XRS_INTERNAL Xrs_Media_GetSubFrame(uint8_t **ppData, uint32_t *pu32Len, uint32_t *pu32W, uint32_t *pu32H,
                                           int32_t s32TimeoutMs);

/**
 * @brief 释放一帧子码流数据
 * @return XRS_OK 成功，其他为错误码
 * @note  必须与 Xrs_Media_GetSubFrame 成对调用。
 */
int32_t XRS_INTERNAL Xrs_Media_ReleaseSubFrame(void);

/**
 * @brief 抓拍一张 JPEG
 *
 * @param ppJpeg     输出参数，JPEG 数据（malloc 分配，调用方 free）
 * @param pu32Len    输出参数，JPEG 长度
 * @param u32Quality JPEG 质量（1~100）
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_Media_CaptureJpeg(uint8_t **ppJpeg, uint32_t *pu32Len, uint32_t u32Quality);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_MEDIA_H__ */
