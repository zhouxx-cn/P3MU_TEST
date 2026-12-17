/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_vcap_define.h
 * @brief   vcap module
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_VCAP_DEFINE_H__
#define __OT_MAPI_VCAP_DEFINE_H__

#include "ot_mapi_comm_define.h"
#include "ot_mapi_comm_adapt_define.h"
#include "ot_mapi_vcap_adapt_define.h"
#include "ot_mapi_errno.h"
#include "ss_log.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     VCAP */
/** @{ */ /** <!-- [VCAP] */


/* Max length of exif description */
#define OT_MAPI_VCAP_EXIF_DRSCRIPTION_LENGTH  32

/* Max and min wb value */
#define OT_MAPI_VCAP_MAX_COLORTEMP            15000
#define OT_MAPI_VCAP_MIN_COLORTEMP            1500

/* Max and min sysgain value */
#define OT_MAPI_VCAP_SYSGAIN_MIN              0x400
#define OT_MAPI_VCAP_SYSGAIN_MAX              0xFFFFFFFF

/* The max number of groups that can be dump at one time */
#define OT_MAPI_VCAP_RAWGROUP_MAX_NUM         8
/* the max number of RAW frames per group */
#define OT_MAPI_VCAP_RAW_EACHGROUP_MAX_NUM    4
/* the min number of RAW frames per group */
#define OT_MAPI_VCAP_RAW_EACHGROUP_MIN_NUM    1
/* LDC */
#define OT_MAPI_VCAP_MAX_LDC_CENTERX_OFFSET   511
#define OT_MAPI_VCAP_MIN_LDC_CENTERX_OFFSET   (-511)
#define OT_MAPI_VCAP_MAX_LDC_CENTERY_OFFSET   511
#define OT_MAPI_VCAP_MIN_LDC_CENTERY_OFFSET   (-511)
#define OT_MAPI_VCAP_MAX_LDC_RATIO_X          100
#define OT_MAPI_VCAP_MIN_LDC_RATIO_X          0
#define OT_MAPI_VCAP_MAX_LDC_RATIO_Y          100
#define OT_MAPI_VCAP_MIN_LDC_RATIO_Y          0
#define OT_MAPI_VCAP_MAX_LDC_RATIO_XY         100
#define OT_MAPI_VCAP_MIN_LDC_RATIO_XY         0
#define OT_MAPI_VCAP_MAX_LDC_RATIO_DISTORTION 500
#define OT_MAPI_VCAP_MIN_LDC_RATIO_DISTORTION (-300)
#define OT_MAPI_VCAP_MIN_SATURATION           0
#define OT_MAPI_VCAP_MAX_SATURATION           100
#define OT_MAPI_VCAP_MIN_LUMA                 0
#define OT_MAPI_VCAP_MAX_LUMA                 100
#define OT_MAPI_VCAP_AE_ZONE_ROW              15
#define OT_MAPI_VCAP_AE_ZONE_COLUMN           17
#define OT_MAPI_VCAP_MIN_CONTRAST             0
#define OT_MAPI_VCAP_MAX_CONTRAST             100
#define OT_MAPI_VCAP_OB_HEIGHT_END            32
#define OT_MAPI_VCAP_OB_HEIGHT_START          0
#define OT_MAPI_VCAP_MFUSION_QUATERNION_NUM   128
typedef enum {
    OT_MAPI_VCAP_SENSOR_UNUSED = 0,
    OT_MAPI_VCAP_SENSOR_HY_S0603,
    OT_MAPI_VCAP_SENSOR_HY006_3814_0011,
    OT_MAPI_VCAP_SENSOR_AHD,
    OT_MAPI_VCAP_SENSOR_BUTT
} OT_MAPI_VCAP_SensorType;

typedef enum {
    OT_MAPI_VCAP_SENSOR_SCENE_NORMAL,
    OT_MAPI_VCAP_SENSOR_SCENE_STANDBY,

    OT_MAPI_VCAP_SENSOR_SCENE_BUT
} OT_MAPI_VCAP_SensorScene;

/* VCAP DUMPRaw info */
typedef struct {
    OT_MAPI_PixelFormat pixFmt;
    OT_MAPI_DumpAttr dumpAttr;
    OT_MAPI_BnrDumpAttr dumpBnrAttr;
} OT_MAPI_VCAP_DumpAttr;

/* VCAP PIPE type  */
typedef enum {
    OT_MAPI_VCAP_PIPE_TYPE_VIDEO,
    OT_MAPI_VCAP_PIPE_TYPE_SNAP,
    OT_MAPI_VCAP_PIPE_TYPE_BUTT
} OT_MAPI_VCAP_PipeType;

/* Aperture value */
typedef struct {
    /* <RW, Range:[F32.0, F1.0], Max F number of Piris's aperture, it's related to the specific iris */
    OT_MAPI_VCAP_IspIrisFNo maxIrisFNOTargetType;

    /* <RW, Range:[F32.0, F1.0], Min F number of Piris's aperture, it's related to the specific iris */
    OT_MAPI_VCAP_IspIrisFNo minIrisFNOTargetType;

    /* <RW, use equivalent gain to present FNO or not */
    TD_BOOL fnoExValid;

    /* <RW, Range:[1, 1024], Max equivalent gain of F number of Piris's aperture, only used
        when bFNOExValid is true, it's related to the specific iris */
    TD_U32 maxIrisFNOTarget;

    /* <RW, Range:[1, 1024], Min equivalent gain of F number of Piris's aperture, only used
        when bFNOExValid is true, it's related to the specific iris */
    TD_U32 minIrisFNOTarget;
} OT_MAPI_VCAP_ApertureInfo;

typedef struct {
    TD_U8 imageDescription[OT_MAPI_VCAP_EXIF_DRSCRIPTION_LENGTH]; /* <Describes image */
    TD_U8 make[OT_MAPI_VCAP_EXIF_DRSCRIPTION_LENGTH];             /* <Shows manufacturer of digital cameras */
    TD_U8 model[OT_MAPI_VCAP_EXIF_DRSCRIPTION_LENGTH];            /* <Shows model number of digital cameras */
    TD_U8 software[OT_MAPI_VCAP_EXIF_DRSCRIPTION_LENGTH];         /* <Shows firmware (internal software of
                                                                    digital cameras) version number */
    TD_U32 meteringMode;
    TD_U32 lightSource;
    TD_U32 focalLength;
    TD_U8 focalLengthIn35mmFilm;
    OT_MAPI_VCAP_GpsInfo gpsInfo;
    OT_MAPI_VCAP_ApertureInfo apertureInfo; /* <set or get Aperture info */
} OT_MAPI_VCAP_SnapExifInfo;

typedef struct {
    TD_U32 gyroFsr;
    TD_U32 accFsr;
    TD_S32 gyroDrift[OT_MAPI_VCAP_AXIS_NUM];
    TD_S32 rotationMatrix[OT_MAPI_VCAP_MATRIX_NUM];
    OT_MAPI_VCAP_MFusionAttr mfusionAttr;
    OT_MAPI_VCAP_MFusionTempDrift tempDrift;
} OT_MAPI_VCAP_MotionSensorInfo;

/* VCAP DIS info */
typedef struct {
    OT_MAPI_DisAttr disAttr;
    OT_MAPI_VCAP_LdcV2Attr ldcV2Attr;
    OT_MAPI_VCAP_DisConfig disConfig;
    OT_MAPI_VCAP_MotionSensorInfo motionSensorInfo;
} OT_MAPI_VCAP_DisAttr;

typedef struct {
    OT_MAPI_Size basSize;     /* <CAP dev0 expected scale resolution, 1/2, 1/3, only when
                              PIPE0 binding Dev0 BAS to take effect, ISP's width and
                              height needs to be set to the BAS output width and height */
    OT_MAPI_VCAP_WdrAttr wdrAttr;
    OT_MAPI_VCAP_IntfMode intfMode;  /* <Interface mode */
    TD_U32 componentMask[OT_MAPI_VCAP_COMPMASK_NUM]; /* <Component mask */
    OT_MAPI_YuvDataSeq dataSeq; /* <Input data sequence (only the YUV format is supported) */
    OT_MAPI_VCAP_DataType dataType; /* <data type */
} OT_MAPI_VCAP_DevAttr;

typedef struct {
    OT_MAPI_Size destSize;                  /* <dynamic attribute, channel Output resolution setting,
                                                     can not be dynamically modified when using GDC */
    OT_MAPI_FrameRateCtrl frameRateCtrl;        /* <dynamic attribute,channel Frame rate control */
    OT_MAPI_CompressMode compressMode; /* <dynamic attribute,channel Compression format */
    OT_MAPI_PixelFormat pixelFormat;        /* <static attribute,[8bit,10bit,12bit,14bit,16bit] */
    OT_MAPI_VideoFormat videoFormat;
    TD_U32 vbPoolBlkCnt;
} OT_MAPI_VCAP_PipeChnAttr;

typedef struct {
    TD_FLOAT frameRate;
    OT_MAPI_Size size;
    OT_MAPI_VCAP_IspBayerFormat bayer;
    OT_MAPI_VCAP_IspSnsMirrorFlipType snsMirrorFlip;
} OT_MAPI_VCAP_PipeIspAttr;

typedef struct {
    TD_U32 bindVcNum;
    OT_MAPI_VCAP_PipeType pipeType;                 /* <static attribute,PIPE attribute */
    OT_MAPI_FrameRateCtrl frameRateCtrl;                /* <dynamic attribute, PIPE attribute */
    OT_MAPI_CompressMode compressMode;         /* <dynamic attribute,PIPE attribute */
    TD_BOOL ispBypass;                              /* <ISP bypass enable */
    OT_MAPI_VCAP_PipeBypassMode pipeBypassMode;     /* <Pipe Bypass Mode */
    /* the attr is not support in current version */
    OT_MAPI_VCAP_FrameInterruptAttr frameIntAttr; /* <Pipe frame int attr */
    OT_MAPI_VCAP_PipeIspAttr ispPubAttr;                             /* <ISP pub attribute */
    TD_U32 vbPoolBlkCnt;
    OT_MAPI_VCAP_PipeChnAttr pipeChnAttr[OT_MAPI_VCAP_PIPE_MAX_CHN_NUM]; /* <attributes corresponding to PIPE channel */
} OT_MAPI_VCAP_PipeAttr;

typedef struct {
    OT_MAPI_VCAP_DevAttr vcapDevAttr; /* <VCAP DEV attribute */

    TD_U32 pipeBindNum;                                               /* <The number of pipe bound to Vcap dev */
    TD_HANDLE pipeIdBind[OT_MAPI_VCAP_MAX_PIPE_NUM];                    /* <The ID of the pipe bound to Vcap dev */
    OT_MAPI_VCAP_PipeAttr vcapPipeAttr[OT_MAPI_VCAP_MAX_PIPE_NUM]; /* <Set attr for the pipe bound to Vcap dev */
} OT_MAPI_VCAP_Attr;

typedef struct {
    OT_MAPI_VCAP_InputMode inputMode;
    OT_MAPI_VCAP_InputDatatype inputDataType;
    TD_BOOL useSerdesDev;
} OT_MAPI_VCAP_InputDevAttr;

typedef struct {
    OT_MAPI_VCAP_SensorType snsType;
    TD_U32 snsMode;
    OT_MAPI_VCAP_WdrMode wdrMode;
    OT_MAPI_Size size;
    OT_MAPI_VCAP_InputDevAttr inputDevAttr;
} OT_MAPI_VCAP_SensorAttr;

typedef struct {
    TD_U32 snsCnt;
    OT_MAPI_VCAP_SensorAttr sensorAttr[OT_MAPI_VCAP_DEV_SENSOR_MAX_NUM];
} OT_MAPI_VCAP_SensorInfo;

typedef struct {
    combo_dev_t devno;
    TD_U32 num;
    TD_U32 extDataBitWidth[MAX_EXT_DATA_TYPE_NUM];
    TD_U32 extDataType[MAX_EXT_DATA_TYPE_NUM];
} OT_MAPI_VCAP_ExtData;

/* redefine a struct for the need of getSensorAllModes.
the difference of OT_MAPI_VCAP_SensorAttr and OT_MAPI_SENSOR_MODE_S is the addition of s32SnsMaxFrameRate */
typedef struct {
    TD_S32 width;  /* it is related to mipi width */
    TD_S32 height; /* it is related to mipi height */
    OT_MAPI_VCAP_WdrMode wdrMode;
    TD_U32 snsMode;
    TD_FLOAT snsMaxFrameRate;
    OT_MAPI_VCAP_ExtData *mipiExtData;
} OT_MAPI_VCAP_SensorMode;

/* NORMAL snap info */
typedef struct {
    /* <Snap frame number [0,0xFFFFFFFF] */
    TD_U32 frameCnt;

    /* <Set PIPE to send first frame repeatedly when offline(Set 2 when defog, set 1 for the others) */
    TD_U32 repeatSendTimes;
} OT_MAPI_VCAP_SnapNormalAttr;

typedef enum {
    OT_MAPI_VCAP_SNAP_CMD_BNR = 0,
    OT_MAPI_VCAP_SNAP_CMD_SHARPEN,
    OT_MAPI_VCAP_SNAP_CMD_BUTT
} OT_MAPI_VCAP_SnapCmd;

typedef struct {
    OT_MAPI_VCAP_SnapType snapType;
    TD_BOOL loadCcm; /* <TD_TRUE:use CCM of SnapIspInfo, TD_FALSE: Algorithm calculate */
    union {
        OT_MAPI_VCAP_SnapNormalAttr normalAttr;
        OT_MAPI_VCAP_SnapProAttr proAttr;
    };
} OT_MAPI_VCAP_SnapAttr;

/* Expand attributes */
typedef enum {
    OT_MAPI_VCAP_CMD_ISP_EXPOURSEATTR,  /* <ISP Expand attributes:Exposure time */
    OT_MAPI_VCAP_CMD_ISP_METERINGMODE,  /* <ISP Expand attributes:Metering mode  */
    OT_MAPI_VCAP_CMD_ISP_WBATTR,        /* <ISP Expand attributes:White balance mode */
    OT_MAPI_VCAP_CMD_ISP_SHARPEN,       /* <ISP Expand attributes:Sharpen */
    OT_MAPI_VCAP_CMD_ISP_LUMA,          /* <ISP Expand attributes:Luma   */
    OT_MAPI_VCAP_CMD_ISP_SATURATION,    /* <ISP Expand attributes:saturation */
    OT_MAPI_VCAP_CMD_ISP_CAC,           /* <ISP Expand attributes:Purple edge correction */
    OT_MAPI_VCAP_CMD_ISP_DNGCOLORPARAM, /* <ISP Expand attributes:Get DNG color information */
    OT_MAPI_VCAP_CMD_ISP_PIPEDIFFATTR,  /* <ISP Expand attributes:Multiple Splicing Differences
                                            ISP Pipe Discrepancy Attributes */
    OT_MAPI_VCAP_CMD_ISP_WDR,           /* <ISP Expand attributes:WDR Attributes, You can set
                                            the synthesis method andits parameters,Related to
                                            ghosting problems, indoor frequency flicker problem,
                                            Fusion mode can improve Flicker problem */
    OT_MAPI_VCAP_CMD_ISP_CONTRAST, /* <ISP Expand attributes:contrastInfo */

    OT_MAPI_VCAP_CMD_ISP_GET_DNGIMAGESTATICINFO, /* <ISP Expand attributes:Get DNG static information */
    OT_MAPI_VCAP_CMD_ISP_GET_EXPOURSEINFO,       /* <ISP Expand attributes:Query AE exposure information  */
    OT_MAPI_VCAP_CMD_ISP_GET_AWBINFO,            /* <ISP Expand attributes:Query AWB information */
    OT_MAPI_VCAP_CMD_ISP_GET_PUBINFO,            /* <ISP Expand attributes:get ISP pub Attributes */

    OT_MAPI_VCAP_CMD_ISP_SET_3AINIT,   /* <ISP Expand attributes:set 3A init Attributes */
    OT_MAPI_VCAP_CMD_ISP_SET_AEDEBUG,  /* <ISP Expand attributes:set AE debug */
    OT_MAPI_VCAP_CMD_ISP_SET_AWBDEBUG, /* <ISP Expand attributes:set AWB debug */

    OT_MAPI_VCAP_CMD_LDC,        /* <CHN Expand attributes:LDC */
    OT_MAPI_VCAP_CMD_ROTATE,     /* <CHN Expand attributes:Rotate  */
    OT_MAPI_VCAP_CMD_MIRRORFLIP, /* <CHN Expand attributes:mirror/flip */

    OT_MAPI_VCAP_CMD_PIPE_GETCMPPARAM, /* <PIPE Expand attributes:ComPressParam */
    OT_MAPI_VCAP_CMD_ENTER_STANDBY,    /* <PIPE Expand attributes:Sensor enter standby mode */
    OT_MAPI_VCAP_CMD_EXIT_STANDBY,     /* <PIPE Expand attributes:Sensor exit standby mode */
    OT_MAPI_VCAP_CMD_RESTART_SENSOR,   /* <PIPE Expand attributes:Sensor restart */
    OT_MAPI_VCAP_CMD_LDCV2,            /* <CHN Expand attributes:LDC */
    OT_MAPI_VCAP_CMD_LDCV3,            /* <CHN Expand attributes:LDC */
    OT_MAPI_VCAP_CMD_LDCV4,            /* <CHN Expand attributes:LDC */
    OT_MAPI_VCAP_CMD_BUTT
} OT_MAPI_VCAP_Cmd;

typedef enum {
    OT_MAPI_VCAP_OP_TYPE_AUTO = 0,
    OT_MAPI_VCAP_OP_TYPE_MANUAL = 1,
    OT_MAPI_VCAP_OP_TYPE_DISABLE = 2,
    OT_MAPI_VCAP_OP_TYPE_BUTT
} OT_MAPI_VCAP_OpType;

/* Expand attributes: Exposure (exposure time, metering mode, sensitivity, exposure compensation) */
typedef struct {
    OT_MAPI_VCAP_OpType expTimeOpType;
    OT_MAPI_VCAP_OpType aGainOpType;
    OT_MAPI_VCAP_OpType dGainOpType;
    OT_MAPI_VCAP_OpType ispDGainOpType;
    TD_U32 exposureTime;
    TD_U32 aGain;
    TD_U32 dGain;
    TD_U32 ispDGain;
} OT_MAPI_VCAP_ExposureManualMode;

typedef struct {
    TD_U32 min;
    TD_U32 max;
} OT_MAPI_VCAP_AeRange;

typedef struct {
    TD_U32 evBias;                       /* <Exposure compensation< [0,0xFFFF] */
    OT_MAPI_VCAP_AeRange sysGainRange;   /* <ISO */
} OT_MAPI_VCAP_ExposureAutoMode;

typedef struct {
    OT_MAPI_VCAP_OpType opType;
    OT_MAPI_VCAP_ExposureManualMode manuExposureMode;
    OT_MAPI_VCAP_ExposureAutoMode autoExposureMode;
} OT_MAPI_VCAP_ExposureAttr;

/* Expand attributes: white balance mode */
typedef struct {
    TD_U32 colorTemp; /* < Unit:Kelvin,1500~15000 */
} OT_MAPI_VCAP_WbManualMode;

typedef struct {
    OT_MAPI_VCAP_OpType opType;
    OT_MAPI_VCAP_WbManualMode wbMode;
} OT_MAPI_VCAP_WbAttr;

/** The current exposure info.OT_MAPI_VCAP_CMD_ISP_GetExposureInfo */
typedef struct {
    TD_U32 expTime;
    TD_U32 aGain;
    TD_U32 dGain;
    TD_U32 ispDGain;
    TD_U32 exposure;
    TD_U32 linesPer500ms;
    TD_U32 pirisFNO;
    TD_U32 longExpTime;
    TD_U32 shortExpTime;
    TD_U32 medianExpTime;
    TD_BOOL exposureIsMAX;
    TD_S16 histError;
    TD_U8 aveLum;
    TD_U32 fps;
    TD_U32 iso;
    TD_U32 refExpRatio;
    TD_U32 firstStableTime;
} OT_MAPI_VCAP_ExposureInfo;

/* the isp init attr is changed in the newest version */
typedef struct {
    TD_BOOL isIrMode;
    TD_U32 expTime;
    TD_U32 aGain;
    TD_U32 dGain;
    TD_U32 ispDGain;
    TD_U32 exposure;
    TD_U32 initIso;
    TD_U32 linesPer500ms;
    TD_U32 pirisFNO;
    TD_U16 wbRgain;
    TD_U16 wbGgain;
    TD_U16 wbBgain;
    TD_U16 sampleRgain;
    TD_U16 sampleBgain;
    TD_U16 ccm[OT_MAPI_VCAP_ISP_CCM_MATRIX_SIZE];
    TD_U32 aeStatPos;
} OT_MAPI_VCAP_IspInitAttr;

typedef struct {
    TD_U8 lumaWgt[OT_MAPI_VCAP_ISP_SHARPEN_LUMA_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 textureStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 edgeStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 textureFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 edgeFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 overShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 underShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];

    TD_U16 motionTextureStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 motionEdgeStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 motionTextureFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 motionEdgeFreq[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 motionOverShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 motionUnderShoot[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];

    TD_U8 shootSupStrength[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 shootSupAdj[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 detailCtrl[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 detailCtrlThreshold[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 edgeFiltStrength[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 edgeFiltMaxCap[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 rGain[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 gGain[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 bGain[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U8 skinGain[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
    TD_U16 maxSharpGain[OT_MAPI_VCAP_ISP_AUTO_ISO_NUM];
} OT_MAPI_VCAP_SharpAutoAttr;

typedef enum {
    OT_MAPI_VCAP_ISP_SHARPEN_NORMAL = 0,
    OT_MAPI_VCAP_ISP_SHARPEN_DETAIL,
    OT_MAPI_VCAP_ISP_SHARPEN_OFF,
    OT_MAPI_VCAP_ISP_SHARPEN_DIFF_NORM,
    OT_MAPI_VCAP_ISP_SHARPEN_DIFF,
    OT_MAPI_VCAP_ISP_SHARPEN_TOTAL,
    OT_MAPI_VCAP_ISP_SHARPEN_TEXTURE,
    OT_MAPI_VCAP_ISP_SHARPEN_EDGE,
    OT_MAPI_VCAP_ISP_SHARPEN_TOTAL_FREQ,
    OT_MAPI_VCAP_ISP_SHARPEN_TEXTURE_FREQ,
    OT_MAPI_VCAP_ISP_SHARPEN_EDGE_FREQ,
    OT_MAPI_VCAP_ISP_SHARPEN_BUTT
} OT_MAPI_VCAP_SharpenDetailMap;

/* Expand attributes: sharpness */
typedef struct {
    TD_U8 lumaWgt[OT_MAPI_VCAP_ISP_SHARPEN_LUMA_NUM];
    TD_U16 textureStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM];
    TD_U16 edgeStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM];
    TD_U16 textureFreq;
    TD_U16 edgeFreq;
    TD_U8 overShoot;
    TD_U8 underShoot;

    TD_U16 motionTextureStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM];
    TD_U16 motionEdgeStrength[OT_MAPI_VCAP_ISP_SHARPEN_GAIN_NUM];
    TD_U16 motionTextureFreq;
    TD_U16 motionEdgeFreq;
    TD_U8 motionOverShoot;
    TD_U8 motionUnderShoot;
    TD_U8 shootSupStrength;
    TD_U8 shootSupAdj;
    TD_U8 detailCtrl;
    TD_U8 detailCtrlThreshold;
    TD_U8 edgeFiltStrength;
    TD_U8 edgeFiltMaxCap;
    TD_U8 rGain;
    TD_U8 gGain;
    TD_U8 bGain;
    TD_U8 skinGain;
    TD_U16 maxSharpGain;
} OT_MAPI_VCAP_SharpManualAttr;

typedef struct {
    TD_BOOL enable;
    TD_BOOL motionEnable;
    TD_U8 motionThreshold0;
    TD_U8 motionThreshold1;
    TD_U16 motionGain0;
    TD_U16 motionGain1;
    TD_U8 skinUMin;
    TD_U8 skinVMin;
    TD_U8 skinUMax;
    TD_U8 skinVMax;
    OT_MAPI_VCAP_OpType opType;
    OT_MAPI_VCAP_SharpenDetailMap  detailMap;
    OT_MAPI_VCAP_SharpManualAttr manualAttr;
    OT_MAPI_VCAP_SharpAutoAttr autoAttr;
} OT_MAPI_VCAP_Sharpen;

/* Expand attributes: brightness */
typedef struct {
    TD_U8 luma; /* <Luma  cmd:OT_MAPI_VCAP_CMD_ISP_LUMA */
} OT_MAPI_VCAP_Luma;

/* Expand attributes: saturation */
typedef struct {
    TD_U8 saturation; /* < saturation  cmd:OT_MAPI_VCAP_CMD_ISP_SATURATION */
} OT_MAPI_VCAP_Saturation;

typedef struct {
    /* RW; Range:[0x0, 0xF]; Format:4.0; AE weighting table */
    TD_U8 weight[OT_MAPI_VCAP_AE_ZONE_ROW][OT_MAPI_VCAP_AE_ZONE_COLUMN];
} OT_MAPI_VCAP_MeteringMode;

/* Expand attributes:mirror and flip */
typedef struct {
    TD_BOOL mirror;
    TD_BOOL flip;
} OT_MAPI_VCAP_MirrorFlipAttr;

/* Expand attributes: contrast */
typedef struct {
    TD_U8 contrast; /* <contrast  cmd:OT_MAPI_VCAP_CMD_ISP_CONTRAST */
} OT_MAPI_VCAP_Contrast;

typedef struct {
    TD_VOID *privateData;
    TD_S32 (*procRawDataCBFunc)(TD_HANDLE vcapPipeHdl, OT_MAPI_FrameData *rawDataInfo, TD_S32 dataCnt,
           const TD_VOID *privateData);
} OT_MAPI_VCAP_RawDataProcCBInfo;

typedef struct {
    TD_S32 sensorType;
    TD_S32 sensorModeCnt;
    const OT_MAPI_VCAP_SensorMode *sensorMode;
} OT_MAPI_VCAP_SensorDescribeInfo;

typedef struct {
    TD_S32 steadyAttenCoef;
    TD_S32 motionAttenCoef;
} OT_MAPI_VCAP_DisAlgAttr;

typedef struct {
    TD_S32 x;
    TD_S32 y;
    TD_S32 z;
    TD_U64 pts;
} OT_MAPI_VCAP_DisMsensorData;

typedef struct {
    TD_S32 num;
    OT_MAPI_VCAP_DisMsensorData data[OT_MAPI_VCAP_MFUSION_QUATERNION_NUM];
} OT_MAPI_VCAP_DisMsensorDataInfo;

typedef struct {
    TD_S32 w;
    TD_S32 x;
    TD_S32 y;
    TD_S32 z;
    TD_U64 pts;
} OT_MAPI_VCAP_DisMfusionData;

typedef struct {
    TD_S32 num;
    OT_MAPI_VCAP_DisMfusionData data[OT_MAPI_VCAP_MFUSION_QUATERNION_NUM];
} OT_MAPI_VCAP_DisMfusionBuf;

typedef struct {
    TD_VOID *privateData;
    TD_S32 (*rotationCompCBFunc)(OT_MAPI_VCAP_DisMsensorDataInfo *gyroInfo, OT_MAPI_VCAP_DisMsensorDataInfo *accInfo,
    OT_MAPI_VCAP_DisMfusionBuf *mfusionBuf, TD_VOID *privateData);
} OT_MAPI_VCAP_RotationCompCBInfo;

/** Null pointer error for vcap */
#define OT_MAPI_VCAP_ENULL_PTR OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
/** illegal parameter error for vcap */
#define OT_MAPI_VCAP_EILLEGAL_PARA OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
/** invalid fd error for vcap */
#define OT_MAPI_VCAP_EINVALID_FD OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_FD)
/** not support error for vcap */
#define OT_MAPI_VCAP_ENOTSUPPORT OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_SUPPORT)
/** not inited error for vcap */
#define OT_MAPI_VCAP_ENOT_INITED OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_INITED)
/** dev\pipe\chn not config attr */
#define OT_MAPI_VCAP_ENOT_CONFIG OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_CONFIG)
/** operate fail */
#define OT_MAPI_VCAP_EOPERATE_FAIL OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_OPERATE_FAIL)
/** no memery for vcap */
#define OT_MAPI_VCAP_ENOMEM OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOMEM)
/** not permit */
#define OT_MAPI_VCAP_ENOT_PERM OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
/** not exist */
#define OT_MAPI_VCAP_EUNEXIST OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_UNEXIST)
/** illegal handle */
#define OT_MAPI_VCAP_EILLEGAL_HANDLE \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_HANDLE)

#define OT_MAPI_VCAP_ETIME_OUT OT_MAPI_DEF_ERR(OT_MAPI_MOD_VCAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_TIME_OUT)

/** @} */ /** <!-- ==== VCAP End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_VCAP_DEFINE_H__ */
