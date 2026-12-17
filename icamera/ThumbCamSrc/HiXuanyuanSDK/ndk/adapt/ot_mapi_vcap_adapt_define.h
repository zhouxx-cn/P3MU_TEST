/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_vcap_adapt_define.h
 * @brief   vcap mapi adapt mpi struct declaration
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_VCAP_ADAPT_DEFINE_H__
#define __OT_MAPI_VCAP_ADAPT_DEFINE_H__

#include "ot_mapi_comm_adapt_define.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_vcap_arch_define.h"
#include "ot_mapi_errno.h"
#include "ss_log.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     VCAP */
/** @{ */ /** <!-- [VCAP] */

#define OT_MAPI_VCAP_COMPMASK_NUM               (2UL)
#define OT_MAPI_VCAP_PRO_MAX_FRAME_NUM          8

#define OT_MAPI_VCAP_AXIS_NUM                   3
#define OT_MAPI_VCAP_MATRIX_NUM                 9
#define OT_MAPI_VCAP_MATRIX_TEMP_NUM            9
#define OT_MAPI_VCAP_TEMP_LUT_SAMPLES           30
#define OT_MAPI_VCAP_MFUSION_LUT_STATUS_NUM     2

/* Sharpen intensity curve number of segments */
#define OT_MAPI_VCAP_ISP_AUTO_ISO_NUM             16
#define OT_MAPI_VCAP_ISP_SHARPEN_LUMA_NUM       32
#define OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM       32

#define OT_MAPI_VCAP_ISP_EXP_RATIO_STRENGTH_NUM      16
#define OT_MAPI_VCAP_ISP_BAYER_CHN_NUM               4
#define OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE             9
#if defined (__SS928V100__)
#define OT_MAPI_VCAP_ISP_LCAC_DET_NUM                3
#endif

#define OT_MAPI_VCAP_CFA_COLORPLANE             3

#define OT_MAPI_VCAP_GPS_NUMBERATOR_DENOMINATOR 2
#define OT_MAPI_VCAP_GPS_LATITUDE_COORDINATE    3

typedef struct {
    OT_MAPI_VCAP_WdrMode wdrMode;
    TD_U32 cacheLine;
    TD_BOOL reverse;
    TD_U32 fusionGrp;
} OT_MAPI_VCAP_WdrAttr;

typedef enum {
    OT_MAPI_VCAP_INPUT_DATA_TYPE_RAW_8BIT = 0,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_RAW_10BIT,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_RAW_12BIT,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_RAW_14BIT,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_RAW_16BIT,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_YUV420_8BIT_NORMAL,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_YUV420_8BIT_LEGACY,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_YUV422_8BIT,
    OT_MAPI_VCAP_INPUT_DATA_TYPE_YUV422_PACKED,

    OT_MAPI_VCAP_INPUT_DATA_TYPE_BUTT
} OT_MAPI_VCAP_InputDatatype;

typedef enum {
    OT_MAPI_VCAP_DATA_TYPE_YUV = 0,
    OT_MAPI_VCAP_DATA_TYPE_RGB = 1,

    OT_MAPI_VCAP_DATA_TYPE_BUTT
} OT_MAPI_VCAP_DataType;

typedef enum {
    OT_MAPI_VCAP_PIPE_BYPASS_NONE,
    OT_MAPI_VCAP_PIPE_BYPASS_FE,
    OT_MAPI_VCAP_PIPE_BYPASS_BE,

    OT_MAPI_VCAP_PIPE_BYPASS_BUTT
} OT_MAPI_VCAP_PipeBypassMode;

/************ frame interrupt attr *******************/
typedef struct {
    OT_MAPI_VCAP_FrameInterruptType intType;
    TD_U32 earlyLine;
} OT_MAPI_VCAP_FrameInterruptAttr;

typedef enum {
    OT_MAPI_VCAP_BAYER_RGGB    = 0,
    OT_MAPI_VCAP_BAYER_GRBG    = 1,
    OT_MAPI_VCAP_BAYER_GBRG    = 2,
    OT_MAPI_VCAP_BAYER_BGGR    = 3,

    OT_MAPI_VCAP_BAYER_BUTT
} OT_MAPI_VCAP_IspBayerFormat;

typedef enum {
    OT_MAPI_VCAP_ISP_SNS_NORMAL      = 0,
    OT_MAPI_VCAP_ISP_SNS_MIRROR      = 1,
    OT_MAPI_VCAP_ISP_SNS_FLIP        = 2,
    OT_MAPI_VCAP_ISP_SNS_MIRROR_FLIP = 3,

    OT_MAPI_VCAP_ISP_SNS_BUTT
} OT_MAPI_VCAP_IspSnsMirrorFlipType;

typedef enum {
    OT_MAPI_VCAP_SNAP_TYPE_NORMAL,
    OT_MAPI_VCAP_SNAP_TYPE_PRO,

    OT_MAPI_VCAP_SNAP_TYPE_BUTT
} OT_MAPI_VCAP_SnapType;

typedef enum {
    OT_MAPI_VCAP_OPERATION_MODE_AUTO = 0,
    OT_MAPI_VCAP_OPERATION_MODE_MANUAL = 1,

    OT_MAPI_VCAP_OPERATION_MODE_BUTT
} OT_MAPI_VCAP_OperationMode;

typedef struct {
    TD_U16 proExpStep[OT_MAPI_VCAP_PRO_MAX_FRAME_NUM];
} OT_MAPI_VCAP_SnapProAutoParm;

typedef struct {
    TD_U32 manExpTime[OT_MAPI_VCAP_PRO_MAX_FRAME_NUM];
    TD_U32 manSysgain[OT_MAPI_VCAP_PRO_MAX_FRAME_NUM];
} OT_MAPI_VCAP_SnapProManualParm;

typedef struct {
    OT_MAPI_VCAP_OperationMode operationMode;
    OT_MAPI_VCAP_SnapProAutoParm autoParam;
    OT_MAPI_VCAP_SnapProManualParm manualParam;
} OT_MAPI_VCAP_SnapProParam;

typedef struct {
    TD_U32  frameCnt;
    TD_U32  repeatSendTimes;
    OT_MAPI_VCAP_SnapProParam proParam;
} OT_MAPI_VCAP_SnapProAttr;

typedef enum {
    OT_MAPI_VCAP_STITCH_ISP_CFG_NORMAL = 0,
    OT_MAPI_VCAP_STITCH_ISP_CFG_SYNC,

    OT_MAPI_VCAP_STITCH_ISP_CFG_BUTT
} OT_MAPI_VCAP_StitchIspCfgMode;

typedef struct {
    TD_BOOL stitch;
    OT_MAPI_VCAP_StitchIspCfgMode mode;
    TD_U32 maxPtsGap;
    TD_U32 pipeNum;
    TD_HANDLE pipeId[OT_MAPI_VCAP_MAX_PIPE_NUM];
} OT_MAPI_VCAP_StitchGrpAttr;

typedef struct {
    TD_CHAR gpsLatitudeRef;
    TD_U32 gpsLatitude[OT_MAPI_VCAP_GPS_LATITUDE_COORDINATE][OT_MAPI_VCAP_GPS_NUMBERATOR_DENOMINATOR];
    TD_CHAR gpsLongitudeRef;
    TD_U32 gpsLongitude[OT_MAPI_VCAP_GPS_LATITUDE_COORDINATE][OT_MAPI_VCAP_GPS_NUMBERATOR_DENOMINATOR];
    TD_U8 gpsAltitudeRef;
    TD_U32 gpsAltitude[OT_MAPI_VCAP_GPS_NUMBERATOR_DENOMINATOR];
} OT_MAPI_VCAP_GpsInfo;

typedef enum {
    OT_MAPI_VCAP_ISP_IRIS_F_NO_32_0 = 0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_22_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_16_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_11_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_8_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_5_6,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_4_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_2_8,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_2_0,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_1_4,
    OT_MAPI_VCAP_ISP_IRIS_F_NO_1_0,

    OT_MAPI_VCAP_ISP_IRIS_F_NO_BUTT,
} OT_MAPI_VCAP_IspIrisFNo;

typedef struct {
    TD_BOOL enable;
    OT_MAPI_LdcAttr ldcAttr;
} OT_MAPI_VCAP_LdcAttr;

typedef struct {
    TD_U32 maxRollDelta;
    TD_S32 finalRoll;
} OT_MAPI_DisRorationCompensation;

typedef struct {
    TD_BOOL enable;
    OT_MAPI_DisRorationCompensation rotationCompensation;
} OT_MAPI_DisRotationCompensationAttr;

typedef struct {
    TD_BOOL enable;
    TD_BOOL gdcBypass;
    TD_U32 movingSubjectLevel;
    TD_S32 rollingShutterCoef;
    TD_S32 timelag;
    TD_U32 viewAngle;
    TD_U32 horizontalLimit;
    TD_U32 verticalLimit;
    TD_BOOL stillCrop;
    TD_U32 strength;
    TD_BOOL enableFixRef;
    OT_MAPI_DisRotationCompensationAttr rotationCompensation;
} OT_MAPI_DisAttr;


typedef struct {
    TD_BOOL enable;                     /* Whether LDCv2 is enbale */
    OT_MAPI_LdcV2Attr attr;
} OT_MAPI_VCAP_LdcV2Attr;

typedef enum {
    OT_MAPI_VCAP_DIS_MODE_4_DOF_GME = 0, /* Only use with GME in 4 dof  */
    OT_MAPI_VCAP_DIS_MODE_6_DOF_GME,     /* Only use with GME in 6 dof  */
    OT_MAPI_VCAP_DIS_MODE_GYRO,          /* Only use with gryo in 6 dof  */
    OT_MAPI_VCAP_DIS_MODE_GYRO_ADVANCE,  /* Only use with gryo advance. */
    OT_MAPI_VCAP_DIS_MODE_HYBRID,  /* Only use with gyro and gme. */
    OT_MAPI_VCAP_DIS_MODE_DOF_BUTT,
} OT_MAPI_VCAP_DisMode;

/* The motion level of camera */
typedef enum {
    OT_MAPI_VCAP_DIS_MOTION_LEVEL_LOW = 0,  /* Low motion level */
    OT_MAPI_VCAP_DIS_MOTION_LEVEL_NORMAL,   /* Normal motion level */
    OT_MAPI_VCAP_DIS_MOTION_LEVEL_HIGH,     /* High motion level */

    OT_MAPI_VCAP_DIS_MOTION_LEVEL_BUTT
} OT_MAPI_VCAP_DisMotionLevel;

/* Different product type used DIS */
typedef enum {
    OT_MAPI_VCAP_DIS_PDT_TYPE_IPC = 0, /* IPC product type */
    OT_MAPI_VCAP_DIS_PDT_TYPE_DV,      /* DV product type */
    OT_MAPI_VCAP_DIS_PDT_TYPE_DRONE,   /* DRONE product type */

    OT_MAPI_VCAP_DIS_PDT_TYPE_BUTT
} OT_MAPI_VCAP_DisPdtType;

typedef struct {
    TD_U32 steadyTimeThr;
    TD_S32 gyroOffset;
    TD_S32 accOffset;
    TD_S32 gyroRms;
    TD_S32 accRms;
    TD_S32 gyroOffsetFactor;
    TD_S32 accOffsetFactor;
    TD_S32 gyroRmsFactor;
    TD_S32 accRmsFactor;
} OT_MAPI_VCAP_MFusionSteadyDetectAttr;

typedef struct {
    OT_MAPI_VCAP_DisMode mode;
    OT_MAPI_VCAP_DisMotionLevel motionLevel;
    OT_MAPI_VCAP_DisPdtType pdtType;
    TD_U32 bufNum;
    TD_U32 cropRatio;
    TD_U32 frameRate;
    TD_U32 gyroOutputRange;
    TD_U32 gyroDataBitWidth;
    TD_BOOL cameraSteady;
    TD_BOOL scale;
} OT_MAPI_VCAP_DisConfig;

typedef struct {
    TD_U32 deviceMask;        /* device mask: gyro,acc or magn */
    TD_U32 temperatureMask;   /* temperature mask: gyro temperature ,acc temperatureor magn temperature */
    OT_MAPI_VCAP_MFusionSteadyDetectAttr steadyDetectAttr;
} OT_MAPI_VCAP_MFusionAttr;

typedef enum {
    OT_MAPI_VCAP_IMU_TEMP_DRIFT_CURV = 0, /* polynomial mode */
    OT_MAPI_VCAP_IMU_TEMP_DRIFT_LUT,      /* lookup table mode */

    OT_MAPI_VCAP_IMU_TEMP_DRIFT_BUTT
} OT_MAPI_VCAP_MFusionTempDriftMode;

typedef struct {
    TD_S32 imuLut[OT_MAPI_VCAP_TEMP_LUT_SAMPLES][OT_MAPI_VCAP_AXIS_NUM];
    TD_S32 gyroLutStatus[OT_MAPI_VCAP_TEMP_LUT_SAMPLES][OT_MAPI_VCAP_MFUSION_LUT_STATUS_NUM];
    TD_S32 rangeMin;
    TD_S32 rangeMax;
    TD_S32 step;
} OT_MAPI_VCAP_MFusionTempDriftLut;

typedef struct {
    OT_MAPI_VCAP_MFusionTempDriftMode mode;        /* temperature drift mode  */
    union {
        TD_S32 tempMatrix[OT_MAPI_VCAP_MATRIX_TEMP_NUM];  /* RW;temperature drift polynomial matrix data */
        OT_MAPI_VCAP_MFusionTempDriftLut tempLut; /* temperature drift  lookup table data */
    };
} OT_MAPI_VCAP_MFusionTempDrift;

/* only ss928 support set/get */
typedef struct {
    TD_BOOL enable; /* RW;Whether LDC is enbale */
    OT_MAPI_LdcV3Attr attr;
} OT_MAPI_VCAP_LdcV3Attr;

/* only hi3516cv610 support set/get,the ldcv4 corresponds to ldcv3 in MPP. */
typedef struct {
    TD_BOOL enable; /* RW;Whether LDC is enbale */
    OT_MAPI_LdcV4Attr attr;
} OT_MAPI_VCAP_LdcV4Attr;

typedef struct {
    TD_U16 rgain;       /* Range: [0x0, 0xFFF]; Multiplier for R  color channel */
    TD_U16 ggain;       /* Range: [0x0, 0xFFF]; Multiplier for G  color channel */
    TD_U16 bgain;       /* Range: [0x0, 0xFFF]; Multiplier for B  color channel */
} OT_MAPI_VCAP_IspDngWbGain;

typedef struct {
    td_u16 colorTemp;                   /* RW;  range:[2000,10000]; format:16.0; the current color temperature */
    td_u16 ccm[OT_ISP_CCM_MATRIX_SIZE]; /* RW;  range: [0x0, 0xFFFF]; format:8.8;
                                           CCM matrixes for different color temperature */
} OT_MAPI_VCAP_IspDngCcmTab;

typedef struct {
    OT_MAPI_VCAP_IspDngWbGain wbGain1;
    OT_MAPI_VCAP_IspDngWbGain wbGain2;
    OT_MAPI_VCAP_IspDngCcmTab ccmTab1; /* the calibration CCM in low colortemper light source */
    OT_MAPI_VCAP_IspDngCcmTab ccmTab2; /* the calibration CCM in high colortemper light source */
} OT_MAPI_VCAP_IspDngColorParam;

typedef struct {
    TD_BOOL debugEn;     /* 1:enable debug, 0:disable debug */
    TD_U64 phyAddr;     /* phy address of debug info */
    TD_U32 depth;       /* depth of debug info */
} OT_MAPI_VCAP_IspDebugInfo;

typedef struct {
    TD_S32 offset[OT_MAPI_VCAP_ISP_BAYER_CHN_NUM];
    TD_U32 gain[OT_MAPI_VCAP_ISP_BAYER_CHN_NUM];
    TD_U16 colorMatrix[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
} OT_MAPI_VCAP_IspPipeDiffAttr;

typedef struct {
    TD_U8 dePurpleCrStr;
    TD_U8 dePurpleCbStr;
} OT_MAPI_VCAP_IspDePurpleStrManualAttr;

/* Defines purple fringing correction automatic attribute */
typedef struct {
    TD_U8 dePurpleCrStr[OT_MAPI_VCAP_ISP_EXP_RATIO_STRENGTH_NUM];
    TD_U8 dePurpleCbStr[OT_MAPI_VCAP_ISP_EXP_RATIO_STRENGTH_NUM];
} OT_MAPI_VCAP_IspDePurpleStrAutoAttr;

/* 59v200 amp version is not support, will be update in the next version */
#if defined (__SS928V100__)
typedef struct {
    TD_BOOL enable;
    TD_U16 purpleDetRange;
    TD_U16 varThr;
    TD_U16 rDetThr[OT_MAPI_VCAP_ISP_LCAC_DET_NUM];
    TD_U16 gDetThr[OT_MAPI_VCAP_ISP_LCAC_DET_NUM];
    TD_U16 bDetThr[OT_MAPI_VCAP_ISP_LCAC_DET_NUM];
    TD_U16 lumaDetThr[OT_MAPI_VCAP_ISP_LCAC_DET_NUM];
    TD_S16 cbCrRatio[OT_MAPI_VCAP_ISP_LCAC_DET_NUM];
    OT_MAPI_VCAP_IspOpType opType;
    OT_MAPI_VCAP_IspDePurpleStrManualAttr manualAttr;
    OT_MAPI_VCAP_IspDePurpleStrAutoAttr autoAttr;
} OT_MAPI_VCAP_IspLocalCacAttr;
#else
/* Purple fringing detection and correction attribute */
typedef struct {
    TD_BOOL enable;
    TD_U16 purpleDetRange;
    TD_U16 varThr;
    OT_MAPI_VCAP_IspOpType opType;
    OT_MAPI_VCAP_IspDePurpleStrManualAttr manualAttr;
    OT_MAPI_VCAP_IspDePurpleStrAutoAttr autoAttr;
} OT_MAPI_VCAP_IspLocalCacAttr;
#endif

typedef enum {
    OT_MAPI_VCAP_AWB_INDOOR_MODE = 0,
    OT_MAPI_VCAP_AWB_OUTDOOR_MODE = 1,

    OT_MAPI_VCAP_AWB_INDOOR_OUTDOOR_BUTT
} OT_MAPI_VCAP_IspAwbIndoorOutdoorStatus;

typedef struct {
    TD_U16 rgain;
    TD_U16 grgain;
    TD_U16 gbgain;
    TD_U16 bgain;
    TD_U16 saturation;
    TD_U16 colorTemp;
    TD_U16 ccm[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];

    TD_U16 lS0CT;
    TD_U16 lS1CT;
    TD_U16 lS0Area;
    TD_U16 lS1Area;
    TD_U8  multiDegree;
    TD_U16 activeShift;
    TD_U32 firstStableTime;
    OT_MAPI_VCAP_IspAwbIndoorOutdoorStatus inOutStatus;
    TD_S16 bv;
} OT_MAPI_VCAP_IspWbInfo;

typedef enum {
    OT_MAPI_VCAP_CFALAYOUT_TYPE_RECTANGULAR = 1,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_A,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_B,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_C,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_D,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_E,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_F,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_G,
    OT_MAPI_VCAP_CFALAYOUT_TYPE_H,

    OT_MAPI_VCAP_CFALAYOUT_TYPE_BUTT
} OT_MAPI_VCAP_DngCfaLayoutType;

typedef struct {
    TD_U16 blcRepeatRows;
    TD_U16 blcRepeatCols;
} OT_MAPI_VCAP_DngBlcRepeatDim;

typedef struct {
    TD_U32 numerator;
    TD_U32 denominator;
} OT_MAPI_VCAP_DngRational;

typedef struct {
    OT_MAPI_VCAP_DngRational defaultScaleH;
    OT_MAPI_VCAP_DngRational defaultScaleV;
} OT_MAPI_VCAP_DngDefaultScale;

typedef struct {
    TD_U16 repeatPatternDimRows;
    TD_U16 repeatPatternDimCols;
} OT_MAPI_VCAP_DngRepeatPatternDim;

typedef struct {
    TD_U8 bitsPerSample;
    TD_U8 cfaPlaneColor[OT_MAPI_VCAP_CFA_COLORPLANE];
    OT_MAPI_VCAP_DngCfaLayoutType cfaLayout;
    OT_MAPI_VCAP_DngBlcRepeatDim blcRepeatDim;
    TD_U32 whiteLevel;
    OT_MAPI_VCAP_DngDefaultScale defaultScale;
    OT_MAPI_VCAP_DngRepeatPatternDim cfaRepeatPatternDim;
    TD_U8 cfaPattern[OT_MAPI_VCAP_ISP_BAYER_CHN_NUM];
} OT_MAPI_VCAP_DngRawFormat;

typedef struct {
    TD_S32 numerator;   /* represents the numerator of a fraction, */
    TD_S32 denominator; /* the denominator. */
} OT_MAPI_VCAP_DngSrational;

typedef struct {
    OT_MAPI_VCAP_DngRawFormat dngRawFormat;
    OT_MAPI_VCAP_DngSrational colorMatrix1[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    OT_MAPI_VCAP_DngSrational colorMatrix2[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    OT_MAPI_VCAP_DngSrational cameraCalibration1[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    OT_MAPI_VCAP_DngSrational cameraCalibration2[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    OT_MAPI_VCAP_DngSrational forwadMatrix1[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    OT_MAPI_VCAP_DngSrational forwadMatrix2[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    TD_U8 calibrationIlluminant1;
    TD_U8 calibrationIlluminant2;
} OT_MAPI_VCAP_DngImageStaticInfo;

typedef struct {
    OT_MAPI_Rect wndRect;
    OT_MAPI_Size snsSize;
    TD_FLOAT frameRate;
    OT_MAPI_VCAP_IspBayerFormat bayer;
    OT_MAPI_VCAP_WdrMode wdrMode;
    TD_U8 snsMode;
} OT_MAPI_VCAP_IspPubAttr;

typedef struct {
    TD_U8 cmpParam[OT_MAPI_VCAP_CMP_PARAM_SIZE];
} OT_MAPI_VCAP_CmpParam;

typedef enum {
    OT_MAPI_VCAP_CROP_ABS_COOR = 0,
    OT_MAPI_VCAP_CROP_RATIO_COOR,

    OT_MAPI_VCAP_CROP_BUTT
} OT_MAPI_VCAP_CropCoordinate;

typedef struct {
    TD_BOOL enable;
    OT_MAPI_VCAP_CropCoordinate cropCoordinate;
    OT_MAPI_Rect cropRect;
} OT_MAPI_VCAP_CropInfo;

typedef enum {
    OT_MAPI_VCAP_DUMP_TYPE_RAW = 0,
    OT_MAPI_VCAP_DUMP_TYPE_YUV = 1,
    OT_MAPI_VCAP_DUMP_TYPE_IR = 2,

    OT_MAPI_VCAP_DUMP_TYPE_BUTT
} OT_MAPI_VCAP_DumpType;

typedef struct {
    TD_BOOL enable;
    TD_U32 depth;
    OT_MAPI_VCAP_DumpType dumpType;
} OT_MAPI_DumpAttr;

typedef struct {
    TD_BOOL enable;
    TD_U32 depth;
} OT_MAPI_BnrDumpAttr;

typedef struct {
    TD_U8   chromaStr[OT_MAPI_VCAP_ISP_BAYER_CHN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8   fineStr[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16  coringWgt[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16  coarseStr[OT_MAPI_VCAP_ISP_BAYER_CHN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
} OT_MAPI_VCAP_IspNrAutoAttr;

typedef struct {
    TD_BOOL enable;
    TD_U32 paramNum;
    OT_MAPI_VCAP_IspNrAutoAttr *ispNrAttr;
} OT_MAPI_VCAP_IspProBnrParam;

typedef struct {
    TD_U8  lumaWgt[OT_MAPI_VCAP_ISP_SHARPEN_LUMA_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16 textureStr[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16 edgeStr[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16 textureFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16 edgeFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  overShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  underShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  shootSupStr[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  shootSupAdj[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  detailCtrl[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  detailCtrlThr[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  edgeFiltStr[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  edgeFiltMaxCap[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  rGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  gGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  bGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  skinGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U16 maxSharpGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8  weakDetailGain[OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
} OT_MAPI_VCAP_IspSharpenAutoAttr;

typedef struct {
    TD_BOOL enable;
    TD_U32 paramNum;
    OT_MAPI_VCAP_IspSharpenAutoAttr *ispShpAttr;
} OT_MAPI_VCAP_IspProSharpenParam;


/** @} */ /** <!-- ==== VCAP adapt End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_VCAP_ADAPT_DEFINE_H__ */
