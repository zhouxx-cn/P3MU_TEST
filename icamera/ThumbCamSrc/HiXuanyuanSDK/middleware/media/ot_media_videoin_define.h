/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2022-2024. All rights reserved.
 * Description: Outer definition for media
 * Author: Software Develop Team
 * Create: 2022-08-19
 */

#ifndef OT_MEDIA_VIDEOIN_DEFINE_H
#define OT_MEDIA_VIDEOIN_DEFINE_H

#include "ot_media_comm_define.h"
#include "ot_mapi_vcap_define.h"
#include "ot_mapi_vproc_define.h"
#include "ot_mapi_venc_define.h"
#include "ss_mapi_osd.h"
#include "ot_mapi_vcap_serdes_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

typedef td_s32 (*OT_MEDIA_GetOsdBitmapCb)(OT_MAPI_OSD_Bitmap *bitmap, td_void *privData);

typedef struct {
    OT_MEDIA_GetOsdBitmapCb getOsdBitmapCb;
    td_void *privData;
} OT_MEDIA_OsdBitmapInfo;

typedef enum {
    OT_MEDIA_PIXEL_FMT_YVU_SEMIPLANAR_420 = 0,
    OT_MEDIA_PIXEL_FMT_YUV_SEMIPLANAR_420,
    OT_MEDIA_PIXEL_FMT_YVU_SEMIPLANAR_422,
    OT_MEDIA_PIXEL_FMT_VY1UY0_PACKAGE_422,
    OT_MEDIA_PIXEL_FMT_ABGR_1555,
    OT_MEDIA_PIXEL_FMT_ABGR_8888,
    OT_MEDIA_PIXEL_FMT_RGB_BAYER_8_BPP,
    OT_MEDIA_PIXEL_FMT_RGB_BAYER_10_BPP,
    OT_MEDIA_PIXEL_FMT_RGB_BAYER_12_BPP,
    OT_MEDIA_PIXEL_FMT_RGB_BAYER_14_BPP,
    OT_MEDIA_PIXEL_FMT_RGB_BAYER_16_BPP,
    OT_MEDIA_PIXEL_FMT_BUTT
} OT_MEDIA_PixelFormat;

typedef struct {
    td_bool isSetInitAttr;
    OT_MAPI_VCAP_IspInitAttr ispInitAttr;
} OT_MEDIA_VcapIspInitAttr;

typedef struct {
    td_bool enable;
    td_u32 isoThresh;
} OT_MEDIA_VcapChnMotionDenoiseAttr;

typedef struct {
    td_bool enable;
    td_handle chnHdl;
    OT_MAPI_Size resolution;
    OT_MAPI_FrameRateCtrl frameRate;  /* dynamic attribute, channel Frame rate control */
    OT_MEDIA_PixelFormat pixelFormat; /* static attribute, [8bit, 10bit, 12bit, 14bit, 16bit] */
    OT_MAPI_Rotation rotate;
    td_bool flip;
    td_bool mirror;
    td_bool isLdcV1;  /* true : ldcV1, false : ldcV3 */
    td_u8 brightness;
    td_u8 saturation;
    td_bool compress;
    td_bool lowDelayEnable;  /* low delay enable. */
    td_u32  lineCnt;       /* range: [16, 8192], low delay shoreline less than chn height */
    OT_MAPI_VCAP_LdcAttr ldcAttr;
    OT_MAPI_VCAP_LdcV3Attr  ldcV3Attr;
    OT_MEDIA_VcapIspInitAttr initAttr;
#ifdef CONFIG_DIS_SUPPORT
    OT_MAPI_VCAP_DisAttr disAttr;
    OT_MAPI_VCAP_DisAlgAttr disAlgAttr;
#endif
    td_u32 chnVbPoolBlkCnt;
    OT_MEDIA_VcapChnMotionDenoiseAttr motionDenoiseAttr;
} OT_MEDIA_VcapPipechnAttr;

typedef struct {
    td_bool ldciTprFltEn;
} OT_MEDIA_IspCtrlParam;

typedef struct {
    td_bool enable;
    td_handle pipeHdl;
    OT_MAPI_VCAP_PipeType pipeType;  /* pipe type, static attribute */
    OT_MAPI_FrameRateCtrl frameRate; /* framerate control, dynamic attribute */
    td_bool bypassIsp;
    td_bool compress;
    td_bool lowDelayEnable;  /* low delay enable. */
    td_u32  lineCnt;       /* range: [16, 8192], low delay shoreline less than pipe height */
    OT_MAPI_VCAP_PipeIspAttr ispPubAttr;
    OT_MAPI_VCAP_FrameInterruptAttr frameInterruptAttr;
    OT_MAPI_VCAP_SnapExifInfo exifInfo;
    OT_MAPI_VCAP_PipeBypassMode pipeBypassMode;
    OT_MEDIA_IspCtrlParam ispCtrlParam;
    OT_MEDIA_VcapPipechnAttr chnAttr[OT_MEDIA_VCAPPIPE_CHN_MAX_CNT];
    td_bool  supportAIBNR;
    td_bool  supportAI3DNR;
    td_u32 pipeVbPoolBlkCnt;
    td_u32 bnrBufferNum;
} OT_MEDIA_VcapPipeAttr;

typedef struct {
    td_bool enable;
    td_u32 viPipe;
    td_u32 masterPipe;
    td_u32 vbCnt;
    OT_MAPI_Size inSize;
    td_char modelPath[OT_APPCOMM_MAX_PATH_LEN];
    td_bool independCrop;
} OT_MEDIA_AIBNR;

#ifdef CFG_AI3DNR_SUPPORT
typedef struct {
    td_bool enable;
    td_u32 viPipe;
    td_u32 vbCnt;
    td_char modelPath[OT_APPCOMM_MAX_PATH_LEN];
    ot_ai3dnr_net_type netType;
} OT_MEDIA_AI3DNR;
#endif


typedef struct {
    td_bool enable;
    td_handle devHdl;
    OT_MAPI_VCAP_WdrMode wdrMode;
    td_u32 cacheLine;
    OT_MAPI_Size resolution;
    OT_MAPI_VCAP_IntfMode interfaceMode;
    td_u32 componentMask[OT_MAPI_VCAP_COMPMASK_NUM];
    OT_MAPI_YuvDataSeq dataSeq;     /* Input data sequence (only the YUV format is supported) */
    OT_MAPI_VCAP_DataType dataType; /* Input data type */
    OT_MEDIA_VcapPipeAttr pipeAttr[OT_MEDIA_VCAPDEV_PIPE_MAX_CNT];
    OT_MEDIA_AIBNR aibnr;
#ifdef CFG_AI3DNR_SUPPORT
    OT_MEDIA_AI3DNR ai3dnr;
#endif
} OT_MEDIA_VcapDevAttr;

typedef struct {
    td_bool enable;
    td_handle vcapDevHdl;
    td_handle vcapPipeHdl;
    OT_MAPI_VCAP_SensorAttr snsAttr;
} OT_MEDIA_VcapCamAttr;

typedef struct {
    td_bool enable;
    td_handle serdesHdl;
    OT_MAPI_VCAP_WdrMode wdrMode;
    td_u32 bindNum;
    td_handle bindDevHdl[OT_MAPI_VCAP_SERDES_BINDDEV_MAX_NUM];
} OT_MEDIA_SerdesAttr;

typedef struct {
    OT_MEDIA_VcapDevAttr vcapDevAttr[OT_MEDIA_VCAP_DEV_MAX_CNT];
    OT_MEDIA_VcapCamAttr vcapCamAttr[OT_MEDIA_VCAP_CAM_MAX_CNT];
    OT_MEDIA_SerdesAttr serdesAttr[OT_MEDIA_SERDES_DEV_MAX_CNT];
} OT_MEDIA_VcapCfg;

typedef struct {
    td_bool enable;
    td_handle vportHdl;
    OT_MAPI_Size resolution;
    OT_MAPI_Size lastResolution; /* The field is added to record the resolution before update when crop enable */
    OT_MAPI_FrameRateCtrl frameRate;
    td_u32 depth;
    OT_MAPI_Rotation rotate;
    td_bool flip;
    td_bool mirror;
    td_bool compress;
    OT_MAPI_VideoFormat videoFormat;
    OT_MEDIA_PixelFormat pixelFormat;
    td_bool supportBufferShare;
    td_bool ctrlByDisp;
    td_bool ctrlByVenc;
    OT_MAPI_VPROC_LowDelayInfo lowDelayInfo;
    td_u32 wrapBufLine;
    td_bool cropEnable;
    OT_MAPI_Rect cropInfo;
    td_u32 portVbPoolBlkCnt;
} OT_MEDIA_VpssPortAttr;

typedef struct {
    td_u32 maxW;
    td_u32 maxH;
    OT_MAPI_FrameRateCtrl frameRate;
    OT_MEDIA_PixelFormat pixelFormat;
    td_bool nrEnable;
    OT_MAPI_VPROC_VpssNrAttr nrAttr;
    td_bool cropEnable;
    OT_MAPI_Rect cropInfo;
} OT_MEDIA_VpssGrpAttr;

typedef struct {
    td_bool enable;
    td_handle vportHdl;
    td_handle bindPortHdl;
    OT_MAPI_Size resolution;
    OT_MAPI_FrameRateCtrl frameRate;
    OT_MAPI_VideoFormat videoFormat;
    OT_MEDIA_PixelFormat pixelFormat;
    td_bool ctrlByDisp;
    td_bool ctrlByVenc;
    td_bool cropEnable;
    OT_MAPI_Rect cropInfo;
    OT_MAPI_VPROC_LowDelayInfo lowDelayInfo;
    td_u32 portVbPoolBlkCnt;
} OT_MEDIA_VpssExtPortAttr;

typedef struct {
    td_bool nrQuickStart;
} OT_MEDIA_VpssModeInfo;

typedef struct {
    td_bool enable;
    td_handle vpssHdl;                /* video processor vpss grp handle */
    td_handle vcapPipeHdl;            /* binded video capture pipe handle */
    td_handle vcapPipeChnHdl;         /* binded video capture pipe chn handle */
    td_bool isLdcV1;                  /* true : ldcV1, false : ldcV3 */
    OT_MAPI_VPROC_LdcAttr ldcAttr;
    OT_MAPI_VPROC_LdcV3Attr ldcV3Attr;
    OT_MEDIA_VpssGrpAttr vpssGrpAttr; /* vproc vpss attribute */
    OT_MEDIA_VpssPortAttr vportAttr[OT_MEDIA_VPSS_PORT_MAX_CNT];
    OT_MEDIA_VpssExtPortAttr extVportAttr[OT_MEDIA_VPSS_EXTPORT_MAX_CNT];
    OT_MEDIA_VpssModeInfo vpssModeInfo;
} OT_MEDIA_VpssAttr;

typedef struct {
    OT_MEDIA_VpssAttr vpssAttr[OT_MEDIA_VPSS_MAX_CNT];
} OT_MEDIA_VprocCfg;

typedef struct {
    OT_MAPI_VENC_CbrAttr cbrAttr;
    td_u32 maxQp;  /* the max QP value of p/b frame, Range: [0, 51] */
    td_u32 minQp;  /* the min QP value of p/b frame, Range: [0, maxQp] */
    td_u32 maxIQp; /* the max QP value of i   frame, Range: [0, 51] */
    td_u32 minIQp; /* the min QP value of i   frame, Range: [0, maxIQp] */
} OT_MEDIA_H264CbrAttr;

typedef struct {
    OT_MAPI_VENC_VbrAttr vbrAttr;
    td_u32 maxQp;  /* the max QP value of p/b frame, Range: [0, 51],     default: 51 */
    td_u32 minQp;  /* the min QP value of p/b frame, Range: [0, maxQp],  default: 24 */
    td_u32 maxIQp; /* the max QP value of i   frame, Range: [0, 51],     default: 51 */
    td_u32 minIQp; /* the min QP value of i   frame, Range: [0, maxIQp], default: 24 */
} OT_MEDIA_H264VbrAttr;

typedef struct {
    OT_MAPI_VENC_QvbrAttr qvbrAttr;
    td_u32 maxQp;           /* the max QP value of p/b frame,   Range: [minQp, 51],           default: 51 */
    td_u32 minQp;           /* the min QP value of p/b frame,   Range: [0, 51],               default: 16 */
    td_u32 maxIQp;          /* the max QP value of i   frame,   Range: [minIQp, 51],          default: 51 */
    td_u32 minIQp;          /* the min QP value of i   frame,   Range: [0, 51],               default: 16 */
    td_s32 bitPercentUL;    /* upper limit of bitrate, unit: %, Range: [bitPercentLL, 180],   default: 125 */
    td_s32 bitPercentLL;    /* lower limit of bitrate, unit: %, Range: [30, 180],             default: 45 */
    td_s32 psnrFluctuateUL; /* upper limit of psnr,             Range: [psnrFluctuateLL, 40], default: 30 */
    td_s32 psnrFluctuateLL; /* lower limit of psnr,             Range: [18, 40],              default: 23 */
} OT_MEDIA_H264H265QvbrAttr;

typedef struct {
    OT_MAPI_VENC_CvbrAttr cvbrAttr;
} OT_MEDIA_H264CvbrAttr;

typedef struct {
    OT_MAPI_VENC_AvbrAttr avbrAttr;
} OT_MEDIA_H264AvbrAttr;

typedef struct {
    OT_MAPI_VENC_CbrAttr cbrAttr;
    td_u32 maxQp;  /* the max QP value of p/b frame, Range: [0, 51] */
    td_u32 minQp;  /* the min QP value of p/b frame, Range: [0, maxQp] */
    td_u32 maxIQp; /* the max QP value of i   frame, Range: [0, 51] */
    td_u32 minIQp; /* the min QP value of i   frame, Range: [0, maxIQp] */
} OT_MEDIA_H265CbrAttr;

typedef struct {
    OT_MAPI_VENC_VbrAttr vbrAttr;
    td_u32 maxQp;  /* the max QP value of p/b frame, Range: [0, 51],     default: 51 */
    td_u32 minQp;  /* the min QP value of p/b frame, Range: [0, maxQp],  default: 24 */
    td_u32 maxIQp; /* the max QP value of i   frame, Range: [0, 51],     default: 51 */
    td_u32 minIQp; /* the min QP value of i   frame, Range: [0, maxIQp], default: 24 */
} OT_MEDIA_H265VbrAttr;

typedef struct {
    OT_MAPI_VENC_CvbrAttr cvbrAttr;
} OT_MEDIA_H265CvbrAttr;

typedef struct {
    OT_MAPI_VENC_AvbrAttr avbrAttr;
} OT_MEDIA_H265AvbrAttr;

typedef struct {
    OT_MAPI_VENC_CbrAttr cbrAttr;
    td_u32 maxQfactor; /* max quantization factor, range: [1, 99] */
    td_u32 minQfactor; /* min quantization factor, range: [1, maxQfactor] */
} OT_MEDIA_MjpegCbrAttr;

typedef struct {
    OT_MAPI_VENC_VbrAttr vbrAttr;
    td_u32 maxQfactor; /* max quantization factor, range: [1, 99] */
    td_u32 minQfactor; /* min quantization factor, range: [1, maxQfactor] */
} OT_MEDIA_MjpegVbrAttr;

typedef struct {
    OT_MAPI_VENC_RcMode rcMode;
    union {
        OT_MEDIA_H264CbrAttr h264CbrAttr;
        OT_MEDIA_H264VbrAttr h264VbrAttr;
        OT_MEDIA_H264H265QvbrAttr h264QvbrAttr;
        OT_MEDIA_H264CvbrAttr h264CvbrAttr;
        OT_MEDIA_H264AvbrAttr h264AvbrAttr;
        OT_MEDIA_H265CbrAttr h265CbrAttr;
        OT_MEDIA_H265VbrAttr h265VbrAttr;
        OT_MEDIA_H264H265QvbrAttr h265QvbrAttr;
        OT_MEDIA_H265CvbrAttr h265CvbrAttr;
        OT_MEDIA_H265AvbrAttr h265AvbrAttr;
        OT_MEDIA_MjpegCbrAttr mjpegCbrAttr;
        OT_MEDIA_MjpegVbrAttr mjpegVbrAttr;
    } vencAttr;
    OT_MAPI_VENC_HierarchicalQp hierarchicalQp;
} OT_MEDIA_RcAttr;

typedef struct {
    td_s32 firstFrameStartQp;
} OT_MEDIA_RCParam;

typedef struct {
    OT_MAPI_VENC_PayloadTypeAttr payloadTypeAttr;
    OT_MEDIA_RcAttr rcAttr;
    OT_MAPI_VENC_GopAttr gopAttr;
    OT_MEDIA_RCParam rcParam;
    OT_MAPI_VENC_IntraRefresh intraRefresh;
} OT_MEDIA_VencChnAttr;

typedef enum {
    OT_MEDIA_VENC_TYPE_REC = 0,
    OT_MEDIA_VENC_TYPE_LIVE,
    OT_MEDIA_VENC_TYPE_SNAP,
    OT_MEDIA_VENC_TYPE_THM,
    OT_MEDIA_VENC_TYPE_BUTT
} OT_MEDIA_VencType;

typedef struct {
    OT_MEDIA_VideoMod bindedMod; /* binded video module: only support vcap/vpss */
    td_u32 bindCnt;
    td_handle modHdl[OT_MEDIA_VENC_BIND_SRC_CNT]; /* binded module handle: vcap-pipe | vproc-vpss */
    td_handle chnHdl[OT_MEDIA_VENC_BIND_SRC_CNT]; /* binded module chn handle: vcap-pipechn | vproc-vpssport */
} OT_MEDIA_VencBindSrc;

typedef struct {
    td_bool enable; /* enable video encoder or not */
    td_handle vencHdl;
    OT_MEDIA_VencType vencType;
    OT_MEDIA_VencBindSrc bindSrc;
    OT_MEDIA_VencChnAttr vencChnAttr;
} OT_MEDIA_VencAttr;

typedef struct {
    OT_MEDIA_VencAttr vencAttr[OT_MEDIA_VENC_MAX_CNT];
} OT_MEDIA_VencCfg;

typedef struct {
    OT_MEDIA_VencChnAttr vencChnAttr;
} OT_MEDIA_VideoInfo;

typedef struct {
    td_u32 osdCnt;
    OT_MAPI_Size baseFontSize;
    OT_MAPI_Size baseImageSize;
    OT_MAPI_OSD_Attr osdAttr[OT_MEDIA_OSD_MAX_CNT];
} OT_MEDIA_OsdCfg;

typedef struct {
    OT_MEDIA_VcapCfg vcapCfg;
    OT_MEDIA_VprocCfg vprocCfg;
    OT_MEDIA_VencCfg vencCfg;
    OT_MEDIA_OsdCfg osdCfg;
} OT_MEDIA_VideoInCfg;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MEDIA_VIDEOIN_DEFINE__H */
