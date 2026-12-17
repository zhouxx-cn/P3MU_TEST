/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2021-2022. All rights reserved.
 *
 * @file   ot_mapi_comm_arch_define.h
 * @brief   comm mapi adapt mpi struct declaration
 * @date  2021-12-23
 */
#ifndef OT_MAPI_COMM_ARCH_DEFINE_H
#define OT_MAPI_COMM_ARCH_DEFINE_H

#include "ot_common_sys.h"
#include "ot_common_vb.h"
#include "ot_mw_type.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define MAPI_ALIGN_ATTRIBUTE          ATTRIBUTE

#define OT_MAPI_MAX_MMZ_NAME_LEN      OT_MAX_MMZ_NAME_LEN
#define OT_MAPI_VB_MAX_COMMON_POOLS   OT_VB_MAX_COMMON_POOLS
#define OT_MAPI_VI_VPSS_MAX_MODE_NUM  OT_VI_MAX_PIPE_NUM
#define OT_MAPI_FRAME_DATA_ADDR_NUM   2
#define OT_MAPI_ADEC_CHN_MAX_NUM     (OT_ADEC_MAX_CHN_NUM / 2)

typedef enum {
    OT_MAPI_PIXEL_FORMAT_RGB_444 = 0,
    OT_MAPI_PIXEL_FORMAT_RGB_555,
    OT_MAPI_PIXEL_FORMAT_RGB_565,
    OT_MAPI_PIXEL_FORMAT_RGB_888,

    OT_MAPI_PIXEL_FORMAT_BGR_444,
    OT_MAPI_PIXEL_FORMAT_BGR_555,
    OT_MAPI_PIXEL_FORMAT_BGR_565,
    OT_MAPI_PIXEL_FORMAT_BGR_888,

    OT_MAPI_PIXEL_FORMAT_ARGB_1555,
    OT_MAPI_PIXEL_FORMAT_ARGB_4444,
    OT_MAPI_PIXEL_FORMAT_ARGB_8565,
    OT_MAPI_PIXEL_FORMAT_ARGB_8888,
    OT_MAPI_PIXEL_FORMAT_ARGB_2BPP,
    OT_MAPI_PIXEL_FORMAT_ARGB_CLUT2,
    OT_MAPI_PIXEL_FORMAT_ARGB_CLUT4,

    OT_MAPI_PIXEL_FORMAT_ABGR_1555,
    OT_MAPI_PIXEL_FORMAT_ABGR_4444,
    OT_MAPI_PIXEL_FORMAT_ABGR_8565,
    OT_MAPI_PIXEL_FORMAT_ABGR_8888,

    OT_MAPI_PIXEL_FORMAT_RGB_BAYER_8BPP,
    OT_MAPI_PIXEL_FORMAT_RGB_BAYER_10BPP,
    OT_MAPI_PIXEL_FORMAT_RGB_BAYER_12BPP,
    OT_MAPI_PIXEL_FORMAT_RGB_BAYER_14BPP,
    OT_MAPI_PIXEL_FORMAT_RGB_BAYER_16BPP,

    OT_MAPI_PIXEL_FORMAT_YVU_PLANAR_422,
    OT_MAPI_PIXEL_FORMAT_YVU_PLANAR_420,
    OT_MAPI_PIXEL_FORMAT_YVU_PLANAR_444,

    OT_MAPI_PIXEL_FORMAT_YVU_SEMIPLANAR_422,
    OT_MAPI_PIXEL_FORMAT_YVU_SEMIPLANAR_420,
    OT_MAPI_PIXEL_FORMAT_YVU_SEMIPLANAR_444,

    OT_MAPI_PIXEL_FORMAT_YUV_SEMIPLANAR_422,
    OT_MAPI_PIXEL_FORMAT_YUV_SEMIPLANAR_420,
    OT_MAPI_PIXEL_FORMAT_YUV_SEMIPLANAR_444,

    OT_MAPI_PIXEL_FORMAT_YUYV_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_YVYU_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_UYVY_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_VYUY_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_YYUV_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_YYVU_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_UVYY_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_VUYY_PACKAGE_422,
    OT_MAPI_PIXEL_FORMAT_VY1UY0_PACKAGE_422,

    OT_MAPI_PIXEL_FORMAT_YUV_400,
    OT_MAPI_PIXEL_FORMAT_UV_420,

    /* SVP data format */
    OT_MAPI_PIXEL_FORMAT_BGR_888_PLANAR,
    OT_MAPI_PIXEL_FORMAT_HSV_888_PACKAGE,
    OT_MAPI_PIXEL_FORMAT_HSV_888_PLANAR,
    OT_MAPI_PIXEL_FORMAT_LAB_888_PACKAGE,
    OT_MAPI_PIXEL_FORMAT_LAB_888_PLANAR,
    OT_MAPI_PIXEL_FORMAT_S8C1,
    OT_MAPI_PIXEL_FORMAT_S8C2_PACKAGE,
    OT_MAPI_PIXEL_FORMAT_S8C2_PLANAR,
    OT_MAPI_PIXEL_FORMAT_S8C3_PLANAR,
    OT_MAPI_PIXEL_FORMAT_S16C1,
    OT_MAPI_PIXEL_FORMAT_U8C1,
    OT_MAPI_PIXEL_FORMAT_U16C1,
    OT_MAPI_PIXEL_FORMAT_S32C1,
    OT_MAPI_PIXEL_FORMAT_U32C1,
    OT_MAPI_PIXEL_FORMAT_U64C1,
    OT_MAPI_PIXEL_FORMAT_S64C1,

    OT_MAPI_PIXEL_FORMAT_BUTT
} OT_MAPI_PixelFormat;

typedef enum {
    OT_MAPI_COMPRESS_MODE_NONE = 0,
    OT_MAPI_COMPRESS_MODE_SEG,
    OT_MAPI_COMPRESS_MODE_SEG_COMPACT,
    OT_MAPI_COMPRESS_MODE_TILE,
    OT_MAPI_COMPRESS_MODE_LINE,
    OT_MAPI_COMPRESS_MODE_FRAME,

    OT_MAPI_COMPRESS_MODE_BUTT
} OT_MAPI_CompressMode;

typedef enum {
    OT_MAPI_VIDEO_FORMAT_LINEAR = 0,       /* nature video line */
    OT_MAPI_VIDEO_FORMAT_TILE_64x16,       /* tile cell: 64pixel x 16line */
    OT_MAPI_VIDEO_FORMAT_TILE_16x8,        /* tile cell: 16pixel x 8line */

    OT_MAPI_VIDEO_FORMAT_BUTT
} OT_MAPI_VideoFormat;

typedef struct {
    TD_U64   miscInfoPhysAddr;
    TD_U64   jpegDcfPhyAddr;
    TD_U64   ispInfoPhyAddr;
    TD_U64   lowDelayPhyAddr;
    TD_U64   bnrMotPhyAddr;
    TD_U64   motionDataPhyAddr;
    TD_U64   frameDngPhyAddr;

    TD_VOID* MAPI_ALIGN_ATTRIBUTE miscInfoVirAddr;       /* misc info */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE jpegDcfVirAddr;        /* JPEG_DCF_S, used in JPEG DCF */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE ispInfoVirAddr;        /* ISP_FRAME_INFO_S, used in ISP debug,
                                                            when get raw and send raw */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE lowDelayVirAddr;       /* used in low delay */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE bnrMotVirtAddr;        /* used for 3dnr from bnr mot */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE motionDataVirAddr;     /* vpss 3dnr use: gme motion data,
                                                            Filter motion data, gyro data. */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE frameDngVirAddr;
} OT_MAPI_VideoSupplement;

/* DSP core id */
typedef enum {
    OT_MAPI_DSP_ID_0 = 0x0,
    OT_MAPI_DSP_ID_1 = 0x1,

    OT_MAPI_DSP_ID_BUTT
} OT_MAPI_SYS_DspId;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MAPI_COMM_ARCH_DEFINE_H */
