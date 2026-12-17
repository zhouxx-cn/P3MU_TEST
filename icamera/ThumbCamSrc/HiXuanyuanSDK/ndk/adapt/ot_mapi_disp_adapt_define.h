/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_disp_adapt_define.h
 * @brief   disp mapi adapt mpi struct declaration
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_DISP_ADAPT_DEFINE_H__
#define __OT_MAPI_DISP_ADAPT_DEFINE_H__

#include "ot_mw_type.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_MAPI_DISP_INTF_CVBS       (0x01L << 0)
#define OT_MAPI_DISP_INTF_VGA        (0x01L << 1)
#define OT_MAPI_DISP_INTF_BT656      (0x01L << 2)
#define OT_MAPI_DISP_INTF_BT1120     (0x01L << 3)
#define OT_MAPI_DISP_INTF_HDMI       (0x01L << 4)
#define OT_MAPI_DISP_INTF_RGB_6BIT   (0x01L << 5)
#define OT_MAPI_DISP_INTF_RGB_8BIT   (0x01L << 6)
#define OT_MAPI_DISP_INTF_RGB_16BIT  (0x01L << 7)
#define OT_MAPI_DISP_INTF_RGB_18BIT  (0x01L << 8)
#define OT_MAPI_DISP_INTF_RGB_24BIT  (0x01L << 9)
#define OT_MAPI_DISP_INTF_MIPI       (0x01L << 10)
#define OT_MAPI_DISP_INTF_MIPI_SLAVE (0x01L << 11)
#define OT_MAPI_DISP_INTF_HDMI1      (0x01L << 12)

typedef  TD_S32 OT_MAPI_DISP_IntfType;

typedef enum {
    OT_MAPI_DISP_OUTPUT_PAL = 0, /* PAL standard */
    OT_MAPI_DISP_OUTPUT_NTSC = 1, /* NTSC standard */
    OT_MAPI_DISP_OUTPUT_960H_PAL = 2, /* ITU-R BT.1302 960 x 576 at 50 Hz (interlaced) */
    OT_MAPI_DISP_OUTPUT_960H_NTSC = 3, /* ITU-R BT.1302 960 x 480 at 60 Hz (interlaced) */

    OT_MAPI_DISP_OUTPUT_640x480_60 = 4, /* VESA 640 x 480 at 60 Hz (non-interlaced) CVT */
    OT_MAPI_DISP_OUTPUT_480P60 = 5, /* 720 x 480 at 60 Hz. */
    OT_MAPI_DISP_OUTPUT_576P50 = 6, /* 720 x 576 at 50 Hz. */
    OT_MAPI_DISP_OUTPUT_800x600_60 = 7, /* VESA 800 x 600 at 60 Hz (non-interlaced) */
    OT_MAPI_DISP_OUTPUT_1024x768_60 = 8, /* VESA 1024 x 768 at 60 Hz (non-interlaced) */
    OT_MAPI_DISP_OUTPUT_720P50 = 9, /* 1280 x 720 at 50 Hz. */
    OT_MAPI_DISP_OUTPUT_720P60 = 10, /* 1280 x 720 at 60 Hz. */
    OT_MAPI_DISP_OUTPUT_1280x800_60 = 11, /* 1280*800@60Hz VGA@60Hz */
    OT_MAPI_DISP_OUTPUT_1280x1024_60 = 12, /* VESA 1280 x 1024 at 60 Hz (non-interlaced) */
    OT_MAPI_DISP_OUTPUT_1366x768_60 = 13, /* VESA 1366 x 768 at 60 Hz (non-interlaced) */
    OT_MAPI_DISP_OUTPUT_1400x1050_60 = 14, /* VESA 1400 x 1050 at 60 Hz (non-interlaced) CVT */
    OT_MAPI_DISP_OUTPUT_1440x900_60 = 15, /* VESA 1440 x 900 at 60 Hz (non-interlaced) CVT Compliant */
    OT_MAPI_DISP_OUTPUT_1680x1050_60 = 16, /* VESA 1680 x 1050 at 60 Hz (non-interlaced) */

    OT_MAPI_DISP_OUTPUT_1080P24 = 17, /* 1920 x 1080 at 24 Hz. */
    OT_MAPI_DISP_OUTPUT_1080P25 = 18, /* 1920 x 1080 at 25 Hz. */
    OT_MAPI_DISP_OUTPUT_1080P30 = 19, /* 1920 x 1080 at 30 Hz. */
    OT_MAPI_DISP_OUTPUT_1080I50 = 20, /* 1920 x 1080 at 50 Hz, interlaced. */
    OT_MAPI_DISP_OUTPUT_1080I60 = 21, /* 1920 x 1080 at 60 Hz, interlaced. */
    OT_MAPI_DISP_OUTPUT_1080P50 = 22, /* 1920 x 1080 at 50 Hz. */
    OT_MAPI_DISP_OUTPUT_1080P60 = 23, /* 1920 x 1080 at 60 Hz. */

    OT_MAPI_DISP_OUTPUT_1600x1200_60 = 24, /* VESA 1600 x 1200 at 60 Hz (non-interlaced) */
    OT_MAPI_DISP_OUTPUT_1920x1200_60 = 25, /* VESA 1920 x 1200 at 60 Hz (non-interlaced) CVT (Reduced Blanking) */
    OT_MAPI_DISP_OUTPUT_1920x2160_30 = 26, /* 1920x2160_30 */
    OT_MAPI_DISP_OUTPUT_2560x1440_30 = 27, /* 2560x1440_30 */
    OT_MAPI_DISP_OUTPUT_2560x1440_60 = 28, /* 2560x1440_60 */
    OT_MAPI_DISP_OUTPUT_2560x1600_60 = 29, /* 2560x1600_60 */

    OT_MAPI_DISP_OUTPUT_3840x2160_24 = 30, /* 3840x2160_24 */
    OT_MAPI_DISP_OUTPUT_3840x2160_25 = 31, /* 3840x2160_25 */
    OT_MAPI_DISP_OUTPUT_3840x2160_30 = 32, /* 3840x2160_30 */
    OT_MAPI_DISP_OUTPUT_3840x2160_50 = 33, /* 3840x2160_50 */
    OT_MAPI_DISP_OUTPUT_3840x2160_60 = 34, /* 3840x2160_60 */
    OT_MAPI_DISP_OUTPUT_4096x2160_24 = 35, /* 4096x2160_24 */
    OT_MAPI_DISP_OUTPUT_4096x2160_25 = 36, /* 4096x2160_25 */
    OT_MAPI_DISP_OUTPUT_4096x2160_30 = 37, /* 4096x2160_30 */
    OT_MAPI_DISP_OUTPUT_4096x2160_50 = 38, /* 4096x2160_50 */
    OT_MAPI_DISP_OUTPUT_4096x2160_60 = 39, /* 4096x2160_60 */
    OT_MAPI_DISP_OUTPUT_7680x4320_30 = 40, /* 7680x4320_30 */

    OT_MAPI_DISP_OUTPUT_240x320_50 = 41, /* 240x320_50 */
    OT_MAPI_DISP_OUTPUT_320x240_50 = 42, /* 320x240_50 */
    OT_MAPI_DISP_OUTPUT_240x320_60 = 43, /* 240x320_60 */
    OT_MAPI_DISP_OUTPUT_320x240_60 = 44, /* 320x240_60 */
    OT_MAPI_DISP_OUTPUT_800x600_50 = 45, /* 800x600_50 */

    OT_MAPI_DISP_OUTPUT_720x1280_60 = 46, /* For MIPI DSI Tx 720 x1280 at 60 Hz */
    OT_MAPI_DISP_OUTPUT_1080x1920_60 = 47, /* For MIPI DSI Tx 1080x1920 at 60 Hz */

    OT_MAPI_DISP_OUTPUT_USER = 48, /* User timing. */

    OT_MAPI_DISP_OUTPUT_BUTT,
} OT_MAPI_DISP_IntfSync;

typedef enum {
    OT_MAPI_DISP_CLK_SOURCE_PLL,        /* Clock source type PLL */
    OT_MAPI_DISP_CLK_SOURCE_LCDMCLK,    /* Clock source type LCDMCLK */
    OT_MAPI_DISP_CLK_SRC_PLL_FOUT4 = 2, /* Clock source type PLL FOUT4 */
    OT_MAPI_DISP_CLK_SRC_FIXED = 3,     /* Clock source type FIXED */

    OT_MAPI_DISP_CLK_SOURCE_BUTT
} OT_MAPI_DISP_ClkSource;

typedef struct {
    TD_U32 fbdiv;
    TD_U32 frac;
    TD_U32 refdiv;
    TD_U32 postdiv1;
    TD_U32 postdiv2;
} OT_MAPI_DISP_UserIntfSyncPll;

typedef enum {
    OT_MAPI_DISP_FIXED_CLK_148_5M  = 0, /* Fixed clock source 148.5MHz */
    OT_MAPI_DISP_FIXED_CLK_134_4M  = 1, /* Fixed clock source 134.4MHz */
    OT_MAPI_DISP_FIXED_CLK_108M    = 2, /* Fixed clock source 108MHz */
    OT_MAPI_DISP_FIXED_CLK_74_25M  = 3, /* Fixed clock source 74.25MHz */
    OT_MAPI_DISP_FIXED_CLK_64M     = 4, /* Fixed clock source 64MHz */
    OT_MAPI_DISP_FIXED_CLK_54M     = 5, /* Fixed clock source 54MHz */
    OT_MAPI_DISP_FIXED_CLK_37_125M = 6, /* Fixed clock source 37.125MHz */
    OT_MAPI_DISP_FIXED_CLK_13_5M   = 7, /* Fixed clock source 13.5MHz */

    OT_MAPI_DISP_FIXED_CLK_BUTT,
} OT_MAPI_DISP_FixedClk;

typedef struct {
    OT_MAPI_DISP_ClkSource clkSource;

    union {
        OT_MAPI_DISP_UserIntfSyncPll userSyncPll;
        TD_U32 lcdMClkDiv;
        OT_MAPI_DISP_FixedClk fixedClk; /* fixed clock.
                                          AUTO: OT_MAPI_DISP_FixedClk:OT_MAPI_DISP_CLK_SRC_FIXED; */
    };
} OT_MAPI_DISP_UserIntfSyncAttr;

typedef enum {
    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_BT601LIMIT = 0, /* Identity matrix.   from BT.601 limit to BT.601 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_BT601LIMIT = 1,  /* Change color space from BT.601 full to BT.601 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_BT601LIMIT = 2, /* Change color space from BT.709 limit to BT.601 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_BT601LIMIT = 3,  /* Change color space from BT.709 full to BT.601 limit */

    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_BT709LIMIT = 4, /* Change color space from BT.601 limit to BT.709 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_BT709LIMIT = 5,  /* Change color space from BT.601 full to BT.709 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_BT709LIMIT = 6, /* Identity matrix.   from BT.709 limit to BT.709 limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_BT709LIMIT = 7,  /* Change color space from BT.709 full to BT.709 limit */

    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_BT601FULL = 8,  /* Change color space from BT.601 limit to BT.601 full */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_BT601FULL = 9,   /* Identity matrix.   from BT.601 full to BT.601 full */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_BT601FULL = 10,  /* Change color space from BT.709 limit to BT.601 full */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_BT601FULL = 11,   /* Change color space from BT.709 full to BT.601 full */

    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_BT709FULL = 12,  /* Change color space from BT.601 limit to BT.709 full */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_BT709FULL = 13,   /* Change color space from BT.601 full to BT.709 full */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_BT709FULL = 14,  /* Change color space from BT.709 limit to BT.709 full */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_BT709FULL = 15,   /* Identity matrix.   from BT.709 full to BT.709 full */

    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_RGBFULL = 16,    /* Change color space from BT.601 limit to RGB full */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_RGBFULL = 17,     /* Change color space from BT.601 full to RGB full */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_RGBFULL = 18,    /* Change color space from BT.709 limit to RGB full */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_RGBFULL = 19,     /* Change color space from BT.709 full to RGB full */

    OT_MAPI_DISP_CSC_MATRIX_BT601LIMIT_TO_RGBLIMIT = 20,   /* Change color space from BT.601 limit to RGB limit */
    OT_MAPI_DISP_CSC_MATRIX_BT601FULL_TO_RGBLIMIT = 21,    /* Change color space from BT.709 full to RGB limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709LIMIT_TO_RGBLIMIT = 22,   /* Change color space from BT.601 limit to RGB limit */
    OT_MAPI_DISP_CSC_MATRIX_BT709FULL_TO_RGBLIMIT = 23,    /* Change color space from BT.709 full to RGB limit */

    OT_MAPI_DISP_CSC_MATRIX_RGBFULL_TO_BT601LIMIT = 24,    /* Change color space from RGB full to BT.601 limit */
    OT_MAPI_DISP_CSC_MATRIX_RGBFULL_TO_BT601FULL = 25,     /* Change color space from RGB full to BT.601 full */
    OT_MAPI_DISP_CSC_MATRIX_RGBFULL_TO_BT709LIMIT = 26,    /* Change color space from RGB full to BT.709 limit */
    OT_MAPI_DISP_CSC_MATRIX_RGBFULL_TO_BT709FULL = 27,     /* Change color space from RGB full to BT.709 full */

    OT_MAPI_DISP_CSC_MATRIX_BUTT,
} OT_MAPI_DISP_CscMatrix;

typedef struct {
    OT_MAPI_DISP_CscMatrix cscMatrix; /* CSC matrix */
    TD_U32 luma; /* Range:    [0, 100]; luminance, default: 50 */
    TD_U32 contrast; /* Range:    [0, 100]; contrast, default: 50 */
    TD_U32 hue; /* Range:    [0, 100]; hue, default: 50 */
    TD_U32 satuature; /* Range:    [0, 100]; satuature, default: 50 */
    TD_BOOL enableExCsc; /* Range: [0, 1]; extended csc switch for luminance, default: 0 */
} OT_MAPI_DISP_CscAttr;

typedef struct {
    TD_BOOL synm; /* sync mode(0:timing,as BT.656; 1:signal,as LCD) */
    TD_BOOL iop;  /* interlaced or progressive display(0:i; 1:p) */
    TD_U8 intfb;  /* interlace bit width while output */

    TD_U16 vact;  /* vertical active area */
    TD_U16 vbb;   /* vertical back blank porch */
    TD_U16 vfb;   /* vertical front blank porch */

    TD_U16 hact;  /* horizontal active area */
    TD_U16 hbb;   /* horizontal back blank porch */
    TD_U16 hfb;   /* horizontal front blank porch */
    TD_U16 hmid;  /* bottom horizontal active area */

    TD_U16 bvact; /* bottom vertical active area */
    TD_U16 bvbb;  /* bottom vertical back blank porch */
    TD_U16 bvfb;  /* bottom vertical front blank porch */

    TD_U16 hpw;   /* horizontal pulse width */
    TD_U16 vpw;   /* vertical pulse width */

    TD_BOOL idv;  /* inverse data valid of output */
    TD_BOOL ihs;  /* inverse horizontal synch signal */
    TD_BOOL ivs;  /* inverse vertical synch signal */
} OT_MAPI_DISP_SyncInfo;

typedef struct {
    TD_U32 bgColor;                  /* Background color of a device, in RGB format. */
    OT_MAPI_DISP_IntfType  intfType; /* Type of a disp interface */
    OT_MAPI_DISP_IntfSync  intfSync; /* Type of a disp interface timing */
    OT_MAPI_DISP_SyncInfo  syncInfo; /* Information about disp interface timings */
} OT_MAPI_DISP_PubAttr;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_DISP_ADAPT_DEFINE_H_ */
