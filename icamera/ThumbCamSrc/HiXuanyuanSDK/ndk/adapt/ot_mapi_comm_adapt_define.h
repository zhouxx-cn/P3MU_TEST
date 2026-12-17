/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file   ot_mapi_comm_adapt_define.h
 * @brief   comm mapi adapt mpi struct declaration
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_COMM_ADAPT_DEFINE_H__
#define __OT_MAPI_COMM_ADAPT_DEFINE_H__

#include "ot_mapi_comm_arch_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     COMM */
/** @{ */ /** <!-- [COMM] */

/*********** vedio comm struct ************/
typedef struct {
    TD_U32 width;
    TD_U32 height;
} OT_MAPI_Size;

typedef struct {
    TD_S32 x;
    TD_S32 y;
} OT_MAPI_Point;

typedef struct {
    TD_S32 x;
    TD_S32 y;
    TD_U32 width;
    TD_U32 height;
} OT_MAPI_Rect;

typedef struct {
    TD_S32 srcFrameRate; /* source frame rate */
    TD_S32 dstFrameRate; /* dest frame rate */
} OT_MAPI_FrameRateCtrl;

typedef enum  {
    OT_MAPI_VIDEO_FIELD_TOP         = 1,    /* even field */
    OT_MAPI_VIDEO_FIELD_BOTTOM      = 2,    /* odd field */
    OT_MAPI_VIDEO_FIELD_INTERLACED  = 3,    /* two interlaced fields */
    OT_MAPI_VIDEO_FIELD_FRAME       = 4,    /* frame */

    OT_MAPI_VIDEO_FIELD_BUTT
} OT_MAPI_VideoField;

typedef enum  {
    OT_MAPI_DYNAMIC_RANGE_SDR8 = 0,
    OT_MAPI_DYNAMIC_RANGE_SDR10,
    OT_MAPI_DYNAMIC_RANGE_HDR10,
    OT_MAPI_DYNAMIC_RANGE_HLG,
    OT_MAPI_DYNAMIC_RANGE_SLF,
    OT_MAPI_DYNAMIC_RANGE_XDR,
    OT_MAPI_DYNAMIC_RANGE_BUTT
} OT_MAPI_DynamicRange;

typedef enum  {
    OT_MAPI_COLOR_GAMUT_BT601 = 0,
    OT_MAPI_COLOR_GAMUT_BT709,
    OT_MAPI_COLOR_GAMUT_BT2020,
    OT_MAPI_COLOR_GAMUT_USER,
    OT_MAPI_COLOR_GAMUT_BUTT
} OT_MAPI_ColorGamut;

typedef enum {
    OT_MAPI_DATA_BIT_WIDTH_8 = 0,
    OT_MAPI_DATA_BIT_WIDTH_10,
    OT_MAPI_DATA_BIT_WIDTH_12,
    OT_MAPI_DATA_BIT_WIDTH_14,
    OT_MAPI_DATA_BIT_WIDTH_16,
    OT_MAPI_DATA_BIT_WIDTH_BUTT
} OT_MAPI_DATA_BitWidth;

typedef enum {
    OT_MAPI_DATA_SEQ_VUVU = 0,
    OT_MAPI_DATA_SEQ_UVUV,
    OT_MAPI_DATA_SEQ_UYVY,
    OT_MAPI_DATA_SEQ_VYUY,
    OT_MAPI_DATA_SEQ_YUYV,
    OT_MAPI_DATA_SEQ_YVYU,

    OT_MAPI_DATA_SEQ_BUTT
} OT_MAPI_YuvDataSeq;

typedef enum {
    OT_MAPI_ROTATION_0   = 0,
    OT_MAPI_ROTATION_90  = 1,
    OT_MAPI_ROTATION_180 = 2,
    OT_MAPI_ROTATION_270 = 3,

    OT_MAPI_ROTATION_BUTT
} OT_MAPI_Rotation;

typedef enum {
    OT_MAPI_ASPECT_RATIO_NONE   = 0,        /* full screen */
    OT_MAPI_ASPECT_RATIO_AUTO   = 1,        /* ratio no change, 1:1 */
    OT_MAPI_ASPECT_RATIO_MANUAL = 2,        /* ratio manual set */

    OT_MAPI_ASPECT_RATIO_BUTT
} OT_MAPI_AspectRatioMode;

typedef struct {
    OT_MAPI_AspectRatioMode mode;      /* aspect ratio mode: none/auto/manual */
    TD_U32                  bgColor;   /* background color, RGB 888 */
    OT_MAPI_Rect            videoRect; /* valid in ASPECT_RATIO_MANUAL mode */
} OT_MAPI_AspectRatioAttr;

/************ sys comm struct *************/
typedef struct {
    TD_BOOL           allOnline;
    TD_U32            frameRate;       /* Input frame rate of VIPROC(linear/Frame mode WDR is the sensor frame rate,
                                          and the line mode WDR is the frame rate after synthesis) */
    TD_U32            fullLinesStd;    /* Total height of sensor, include of VBlank */
    OT_MAPI_Size      largeStreamSize; /* VENC Large Stream Size */
    OT_MAPI_Size      smallStreamSize; /* VENC Small Stream Size */
} OT_MAPI_SYS_VprocVencWrapParam;

typedef enum {
    OT_MAPI_VB_REMAP_MODE_NONE    = 0,  /* no remap */
    OT_MAPI_VB_REMAP_MODE_NOCACHE = 1,  /* no cache remap */
    OT_MAPI_VB_REMAP_MODE_CACHED  = 2,  /* cache remap, if you use this mode, you should flush cache by yourself */
    OT_MAPI_VB_REMAP_MODE_BUTT
} OT_MAPI_SYS_VbRemapMode;

typedef struct {
    TD_U64 blkSize;
    TD_U32 blkCnt;
    OT_MAPI_SYS_VbRemapMode remapMode;
    TD_CHAR mmzName[OT_MAPI_MAX_MMZ_NAME_LEN];
} OT_MAPI_SYS_VbPoolConfig;

typedef struct {
    TD_U32 maxPoolCnt;     /* max count of pools, (0,VB_MAX_POOLS]  */
    OT_MAPI_SYS_VbPoolConfig commPool[OT_MAPI_VB_MAX_COMMON_POOLS];
} OT_MAPI_SYS_VbConfig;

typedef enum {
    OT_MAPI_VI_OFFLINE_VPSS_OFFLINE = 0,
    OT_MAPI_VI_OFFLINE_VPSS_ONLINE,
    OT_MAPI_VI_ONLINE_VPSS_OFFLINE,
    OT_MAPI_VI_ONLINE_VPSS_ONLINE,
    OT_MAPI_VI_PARALLEL_VPSS_OFFLINE,
    OT_MAPI_VI_PARALLEL_VPSS_PARALLEL,
    OT_MAPI_VI_VPSS_MODE_BUTT
} OT_MAPI_ViVpssMode;

typedef struct {
    OT_MAPI_ViVpssMode mode[OT_MAPI_VI_VPSS_MAX_MODE_NUM];
} OT_MAPI_SYS_ViVpssMode;

#define OT_MAPI_DCF_DRSCRIPTION_LENGTH  32
#define OT_MAPI_DCF_CAPTURE_TIME_LENGTH 20

typedef struct {
    TD_U8       imageDescription[OT_MAPI_DCF_DRSCRIPTION_LENGTH];    /* Describes image */
    TD_U8       make[OT_MAPI_DCF_DRSCRIPTION_LENGTH];                /* Shows manufacturer of digital cameras */
    TD_U8       model[OT_MAPI_DCF_DRSCRIPTION_LENGTH];           /* Shows model number of digital cameras */
    TD_U8       software[OT_MAPI_DCF_DRSCRIPTION_LENGTH];       /* Shows firmware (internal software of digital cameras)
                                                            * version number */

    TD_U8       lightSource;     /* Light source, actually this means white balance setting. '0' means unknown,
                                    '1' daylight, '2' fluorescent, '3' tungsten, '10' flash, '17' standard light A,
                                    '18' standard light B, '19' standard light C, '20' D55, '21' D65, '22' D75,
                                    '255' other */
    TD_U32      focalLength;        /* Focal length of lens used to take image. Unit is millimeter */
    TD_U8       sceneType;          /* Indicates the type of scene. Value '0x01'
                                        means that the image was directly photographed. */
    TD_U8       customRendered;        /* Indicates the use of special processing on image data, such as rendering
                                            geared to output. 0 = Normal process  1 = Custom process */
    TD_U8       focalLengthIn35mmFilm;  /* Indicates the equivalent focal length assuming a 35mm film camera, in mm */
    TD_U8       sceneCaptureType;  /* Indicates the type of scene that was shot. 0 = Standard,1 = Landscape,
                                        2 = Portrait,3 = Night scene. */
    TD_U8       gainControl;     /* Indicates the degree of overall image gain adjustment. 0 = None,1 = Low gain up,
                                    2 = High gain up,3 = Low gain down,4 = High gain down. */
    TD_U8       contrast;    /* Indicates the direction of contrast processing applied by the camera when the image
                                was shot. 0 = Normal,1 = Soft,2 = Hard */
    TD_U8       saturation;   /* Indicates the direction of saturation processing applied by the camera when the image
                                was shot. 0 = Normal,1 = Low saturation,2 = High saturation */
    TD_U8       sharpness;    /* Indicates the direction of sharpness processing applied by the camera when the image
                                    was shot. 0 = Normal,1 = Soft,2 = Hard . */
    TD_U8       meteringMode;     /* Exposure metering method. '0' means unknown, '1' average, '2' center weighted
                                    average, '3' spot, '4' multi-spot, '5' multi-segment, '6' partial, '255' other */
} OT_MAPI_IspDcfConstInfo;

typedef struct {
    TD_U32      iSOSpeedRatings;      /* CCD sensitivity equivalent to Ag-Hr film speedrate */
    TD_U32      exposureTime;         /* Exposure time (reciprocal of shutter speed). */
    TD_U32      exposureBiasValue;    /* Exposure bias (compensation) value of taking picture */
    TD_U8       exposureProgram;       /* Exposure program that the camera used when image was taken.
                                         '1' means manual control, '2' program normal, '3' aperture priority,
                                         '4' shutter priority, '5' program creative (slow program),
                                         '6' program action(high-speed program), '7' portrait mode,
                                         '8' landscape mode */
    TD_U32      fNumber;              /* The actual F-number (F-stop) of lens when the image was taken */
    TD_U32      maxApertureValue;     /* Maximum aperture value of lens. */
    TD_U8       exposureMode;          /* Indicates the exposure mode set when the image was shot.
                                                   0 = Auto exposure,1 = Manual exposure, 2 = Auto bracket */
    TD_U8       whiteBalance;          /* Indicates the white balance mode set when the image was shot.
                                                     0 = Auto white balance ,1 = Manual white balance */
} OT_MAPI_IspDcfUpdateInfo;

typedef struct {
    OT_MAPI_IspDcfConstInfo  ispDcfConstInfo;
    OT_MAPI_IspDcfUpdateInfo ispDcfUpdateInfo;
} OT_MAPI_IspDcfInfo;

typedef struct {
    TD_U8     captureTime[OT_MAPI_DCF_CAPTURE_TIME_LENGTH]; /* The date and time when the picture data was generated */
    TD_BOOL   flash;                                      /* whether the picture is captured when a flash lamp is on */
    TD_U32    digitalZoomRatio;                         /* Indicates the digital zoom ratio when the image was shot.
                                                            If the numerator of the recorded value is 0, this indicates
                                                            that digital zoom was not used. */
    OT_MAPI_IspDcfInfo  ispDcfInfo;
} OT_MAPI_JpegDcf;

#define OT_MAPI_CFACOLORPLANE     3
#define OT_MAPI_DNG_NP_SIZE       6
#define OT_MAPI_ISP_BAYER_CHN     4

typedef struct {
    TD_U32 numerator;    /* represents the numerator of a fraction, */
    TD_U32 denominator;  /* the denominator. */
} OT_MAPI_DngRational;

/*
Defines the structure of DNG image dynamic information
*/
typedef struct {
    TD_U32 blackLevel[OT_MAPI_ISP_BAYER_CHN];           /* RO;Range: [0x0, 0xFFFF]; black level */
    OT_MAPI_DngRational asShotNeutral[OT_MAPI_CFACOLORPLANE]; /* specifies the selected white balanceat time
                                                  of capture, encoded as the coordinates of a perfectly neutral color
                                                  in linear reference space values. */
    TD_DOUBLE noiseProfile[OT_MAPI_DNG_NP_SIZE];          /* RO;describes the amount of noise in a raw image */
} OT_MAPI_DngImageDynamicInfo;

typedef struct {
    TD_BOOL aspect;
    TD_S32 xRatio;
    TD_S32 yRatio;
    TD_S32 xyRatio;
    TD_S32 centerXOffset;
    TD_S32 centerYOffset;
    TD_S32 distortionRatio;
} OT_MAPI_LdcAttr;

#if defined (__SS928V100__) || defined (__HI3516DV500__) || defined (__HI3519DV500__) || defined(__HI3516CV610__)
#define OT_MAPI_LDC_SRC_LENS_COEF_SEG          1
#define OT_MAPI_LDC_DES_LENS_COEF_SEG          1
#define OT_MAPI_LDC_SRC_LENS_COEF_NUM          9
#define OT_MAPI_LDC_DES_LENS_COEF_NUM          14
#else
#define OT_MAPI_LDC_SRC_LENS_COEF_SEG          2
#define OT_MAPI_LDC_DES_LENS_COEF_SEG          3
#define OT_MAPI_LDC_SRC_LENS_COEF_NUM          4
#define OT_MAPI_LDC_DES_LENS_COEF_NUM          4
#endif
#define OT_MAPI_LDC_DST_LENS_COEF_SEG_POINT    (OT_MAPI_LDC_DES_LENS_COEF_SEG - 1)

typedef struct {
    TD_S32 focalLenX;              /* focal length in horizontal direction, with 2 decimal numbers */
    TD_S32 focalLenY;              /* focal length in vertical direction, with 2 decimal numbers */
    TD_S32 coorShiftX;             /* coordinate of image center, with 2 decimal numbers */
    TD_S32 coorShiftY;             /* Y coordinate of image center, with 2 decimal numbers */
    TD_S32 srcCaliRatio[OT_MAPI_LDC_SRC_LENS_COEF_SEG][OT_MAPI_LDC_SRC_LENS_COEF_NUM];
                                  /* lens distortion coefficients of the source image, with 5 decimal numbers */
    TD_S32 dstCaliRatio[OT_MAPI_LDC_DES_LENS_COEF_SEG][OT_MAPI_LDC_DES_LENS_COEF_NUM];
                                  /* lens distortion coefficients, with 5 decimal numbers */
    TD_S32 maxDu;                  /* max undistorted distance before 3rd polynomial drop, with 16bits decimal */
} OT_MAPI_LdcV2Attr;

typedef struct {
    TD_BOOL aspect;
    TD_S32 xRatio;
    TD_S32 yRatio;
    TD_S32 xyRatio;
    TD_S32 focalLenX;
    TD_S32 focalLenY;
    TD_S32 coordShiftX;
    TD_S32 coordShiftY;
    TD_S32 srcCalibrationRatio[OT_MAPI_LDC_SRC_LENS_COEF_NUM];
    TD_S32 srcCalibrationRatioNext[OT_MAPI_LDC_SRC_LENS_COEF_NUM];
    TD_U32 coefIntpRatio;
} OT_MAPI_LdcV3Attr;

typedef enum {
    OT_MAPI_LDC_VIEW_TYPE_ALL  = 0,
    OT_MAPI_LDC_VIEW_TYPE_CROP = 1,
    OT_MAPI_LDC_VIEW_TYPE_BUTT,
} OT_MAPI_LdcViewType;

typedef struct {
    OT_MAPI_LdcViewType viewType;
    TD_S32 centerXOffset;
    TD_S32 centerYOffset;
    TD_S32 distortionRatio;
    TD_S32 minRatio;
} OT_MAPI_LdcV4Attr;

typedef enum {
    OT_MAPI_VPROC_LUT_CELL_SIZE_16,
    OT_MAPI_VPROC_LUT_CELL_SIZE_32,
    OT_MAPI_VPROC_LUT_CELL_SIZE_64,
    OT_MAPI_VPROC_LUT_CELL_SIZE_128,
    OT_MAPI_VPROC_LUT_CELL_SIZE_256,
    OT_MAPI_VPROC_LUT_CELL_SIZE_BUTT
} OT_MAPI_VPROC_LutCellSize;

typedef struct {
    TD_U32  inWidth;
    TD_U32  inHeight;
    OT_MAPI_VPROC_LutCellSize cellSize;
} OT_MAPI_VPROC_GdcParam;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_COMM_ADAPT_DEFINE_H__ */
