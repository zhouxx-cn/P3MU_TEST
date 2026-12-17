/**
* Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
*
* @file         ot_mapi_venc_adapt_define.h
* @brief       venc mapi adapt mpi struct declaration
* @date       2019/09/06
*/
#ifndef __OT_MAPI_VENC_ADAPT_DEFINE_H__
#define __OT_MAPI_VENC_ADAPT_DEFINE_H__

#include "ot_mapi_venc_arch_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_MAPI_VENC_MPF_MAX_CNT            2
#define OT_MAPI_VENC_HIERARCHICAL_QP_NUM    4
#define OT_MAPI_VENC_TEXTURE_THRESHOLD_SIZE 16


/* <H264,H265 and MJPEG attr are the same, Data structure reference MPI
       the attribute of constant bit rate */
typedef struct {
    TD_U32      gop;                    /* Range:[1, 65536]; the interval of I Frame, MJPEG is invalid. */
    TD_U32      statTime;               /* Range:[1, 60]; the rate statistic time, the unit is senconds(s) */
    TD_U32      srcFrameRate;           /* Range:[1, 240]; the input frame rate of the venc chnnel */
    TD_U32      dstFrameRate;           /* Range:[0.015625, 240]; the target frame rate of the venc chnnel,
                                           can not be larger than u32SrcFrameRate */
    TD_U32      bitRate;                /* Range:[2, 614400]; average bitrate */
} OT_MAPI_VENC_CbrAttr;

/* <H264,H265 and MJPEG attr are the same, Data structure reference MPI
       the attribute of variable bit rate */
typedef struct {
    TD_U32      gop;                     /* Range:[1, 65536]; the interval of ISLICE, MJPEG is invalid. */
    TD_U32      statTime;                /* Range:[1, 60]; the rate statistic time, the unit is senconds(s) */
    TD_U32      srcFrameRate;            /* Range:[1, 240]; the input frame rate of the venc chnnel */
    TD_U32      dstFrameRate;            /* Range:[0.015625, 240]; the target frame rate of the venc chnnel,
                                            can not be larger than u32SrcFrameRate */
    TD_U32      maxBitRate;              /* Range:[2, 614400];the max bitrate */
} OT_MAPI_VENC_VbrAttr;

/* <H264,H265 attr are the same, Data structure reference MPI
       the attribute of cvbr */
typedef struct {
    TD_U32      gop;                     /* Range:[1, 65536]; the interval of ISLICE. */
    TD_U32      statTime;                /* Range:[1, 60]; the rate statistic time, the unit is senconds(s) */
    TD_U32      srcFrameRate;            /* Range:[1, 240]; the input frame rate of the venc chnnel */
    TD_U32      dstFrameRate;            /* Range:[0.015625, 240]; the target frame rate of the venc chnnel,
                                            can not be larger than u32SrcFrameRate */
    TD_U32      maxBitRate;              /* Range:[2, 614400];the max bitrate */

    TD_U32      shortTermStatTime;       /* Range:[1, 120]; the long-term rate statistic time,
                                            the unit is second (s) */
    TD_U32      longTermStatTime;        /* Range:[1, 1440]; the long-term rate statistic time,
                                            the unit is u32LongTermStatTimeUnit */
    TD_U32      longTermMaxBitrate;      /* Range:[2, 614400];the long-term target max bitrate,
                                            can not be larger than u32MaxBitRate,the unit is kbps */
    TD_U32      longTermMinBitrate;      /* Range:[0, 614400];the long-term target min bitrate,
                                            can not be larger than u32LongTermMaxBitrate,the unit is kbps */
} OT_MAPI_VENC_CvbrAttr;

/* <H264,H265 attr are the same, Data structure reference MPI
       the attribute of avbr */
typedef struct {
    TD_U32      gop;                  /* Range:[1, 65536]; the interval of ISLICE. */
    TD_U32      statTime;             /* Range:[1, 60]; the rate statistic time, the unit is senconds(s) */
    TD_U32      srcFrameRate;         /* Range:[1, 240]; the input frame rate of the venc chnnel */
    TD_U32      dstFrameRate;         /* Range:[0.015625, 240]; the target frame rate of the venc chnnel,
                                         can not be larger than u32SrcFrameRate */
    TD_U32      maxBitRate;           /* Range:[2, 614400];the max bitrate */
} OT_MAPI_VENC_AvbrAttr;

/* <H264,H265 attr are the same, Data structure reference MPI
       the attribute of qvbr */
typedef struct {
    TD_U32      gop;                   /* Range:[1, 65536];the interval of ISLICE. */
    TD_U32      statTime;              /* Range:[1, 60]; the rate statistic time, the unit is senconds(s) */
    TD_U32      srcFrameRate;          /* Range:[1, 240]; the input frame rate of the venc chnnel */
    TD_U32      dstFrameRate;          /* Range:[0.015625, 240]; the target frame rate of the venc chnnel,
                                          can not be larger than u32SrcFrameRate */
    TD_U32      targetBitRate;         /* Range:[2, 614400]; the target bitrate */
} OT_MAPI_VENC_QvbrAttr;

typedef struct {
    TD_U8        largeThumbNailNum; /* Range:[0, 2]; the large thumbnail pic num of the MPF */
    OT_MAPI_Size largeThumbNailSize[OT_MAPI_VENC_MPF_MAX_CNT]; /* The resolution of large ThumbNail */
} OT_MAPI_VENC_MpfConfig;

typedef enum {
    OT_MAPI_VENC_PIC_RECEIVE_SINGLE = 0,
    OT_MAPI_VENC_PIC_RECEIVE_MULTI,
    OT_MAPI_VENC_PIC_RECEIVE_BUTT
} OT_MAPI_VENC_PicReceiveMode;

/* Jpeg snap mode */
typedef enum {
    OT_MAPI_JPEG_ENCODE_ALL   = 0, /* Jpeg channel snap all the pictures when started. */
    OT_MAPI_JPEG_ENCODE_SNAP  = 1, /* Jpeg channel snap the flashed pictures when started. */
    OT_MAPI_JPEG_ENCODE_BUTT,
} OT_MAPI_VENC_JpegEncodeMode;

/* the nalu type of H264E */
typedef enum {
    OT_MAPI_VENC_H264E_NALU_BSLICE = 0,                         /* B SLICE types */
    OT_MAPI_VENC_H264E_NALU_PSLICE = 1,                         /* P SLICE types */
    OT_MAPI_VENC_H264E_NALU_ISLICE = 2,                         /* I SLICE types */
    OT_MAPI_VENC_H264E_NALU_IDRSLICE = 5,                       /* IDR SLICE types */
    OT_MAPI_VENC_H264E_NALU_SEI    = 6,                         /* SEI types */
    OT_MAPI_VENC_H264E_NALU_SPS    = 7,                         /* SPS types */
    OT_MAPI_VENC_H264E_NALU_PPS    = 8,                         /* PPS types */
    OT_MAPI_VENC_H264E_NALU_BUTT
} OT_MAPI_VENC_H264ENaluType;

/* the pack type of JPEGE */
typedef enum {
    OT_MAPI_VENC_JPEGE_PACK_ECS = 5,                            /* ECS types */
    OT_MAPI_VENC_JPEGE_PACK_APP = 6,                            /* APP types */
    OT_MAPI_VENC_JPEGE_PACK_VDO = 7,                            /* VDO types */
    OT_MAPI_VENC_JPEGE_PACK_PIC = 8,                            /* PIC types */
    OT_MAPI_VENC_JPEGE_PACK_DCF = 9,                            /* DCF types */
    OT_MAPI_VENC_JPEGE_PACK_DCF_PIC = 10,                       /* DCF PIC types */
    OT_MAPI_VENC_JPEGE_PACK_BUTT
} OT_MAPI_VENC_JpegPackType;

/* Defines the frame type and reference attributes of the H.264/H.265 frame skipping reference streams
     H264 and H265 attr are the same, Data structure reference MPI */
typedef enum {
    OT_MAPI_VENC_BASE_IDRSLICE = 0,            /* the Idr frame at Base layer */
    OT_MAPI_VENC_BASE_PSLICE_REFTOIDR,         /* the P frame at Base layer, referenced by other frames
                                                  at Base layer and reference to Idr frame */
    OT_MAPI_VENC_BASE_PSLICE_REFBYBASE,        /* the P frame at Base layer, referenced by other frames
                                                  at Base layer */
    OT_MAPI_VENC_BASE_PSLICE_REFBYENHANCE,     /* the P frame at Base layer, referenced by other frames
                                                  at Enhance layer */
    OT_MAPI_VENC_ENHANCE_PSLICE_REFBYENHANCE,  /* the P frame at Enhance layer, referenced by other frames
                                                  at Enhance layer */
    OT_MAPI_VENC_ENHANCE_PSLICE_NOTFORREF,     /* the P frame at Enhance layer ,not referenced */
    OT_MAPI_VENC_ENHANCE_PSLICE_BUTT
} OT_MAPI_VENC_RefType;

/* the attribute of the normalp */
typedef struct {
    TD_S32   iPQpDelta;           /* Range:[-10, 30]; QP variance between P frame and I frame */
} OT_MAPI_VENC_NormalPGop;

/* the attribute of the dualp */
typedef struct {
    TD_U32 sPInterval;            /* Range:[0, 65536]; Interval of the special P frames,
                                         1 is not supported and should be less than Gop */
    TD_S32 sPQpDelta;             /* Range:[-10, 30]; QP variance between P frame and special P frame */
    TD_S32 iPQpDelta;             /* Range:[-10, 30]; QP variance between P frame and I frame */
} OT_MAPI_VENC_DualPGop;

/* the attribute of the smartp */
typedef struct {
    TD_U32  bgInterval;           /* Interval of the long-term reference frame, can not be less than gop */
    TD_S32  bgQpDelta;            /* Range:[-10, 30]; QP variance between P frame and Bg frame */
    TD_S32  viQpDelta;            /* Range:[-10, 30]; QP variance between P frame and virtual I  frame */
} OT_MAPI_VENC_SmartPGop;

/* the attribute of the bipredb */
typedef struct {
    TD_U32 bFrmNum;              /* Range:[1, 3]; Number of B frames */
    TD_S32 bQpDelta;             /* Range:[-10, 30]; QP variance between P frame and B frame */
    TD_S32 iPQpDelta;            /* Range:[-10, 30]; QP variance between P frame and I frame */
} OT_MAPI_VENC_BipredBGop;

/* The param of H264e cbr */
typedef struct {
    TD_U32  minIprop;                /* Range:[1, 100]; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* Range:[1, 100]; the max ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_U32  maxQp;                   /* Range:[0, 51];the max QP value */
    TD_U32  minQp;                   /* Range:[0, 51]; the min QP value,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; max qp for i frame */
    TD_U32  minIQp;                  /* Range:[0, 51]; min qp for i frame,can not be larger than u32MaxIQp */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; Range:max number of re-encode times */
    TD_BOOL qpMapEn;                   /* Range:[0, 1]; enable qpmap */
} OT_MAPI_VENC_H264CbrParam;

/* The param of H264e vbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100]; Indicates the ratio of the current bit rate to
                                            the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* Range:[1, 100] ; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* Range:[1, 100] ; the max ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; max number of re-encode times */
    TD_BOOL qpMapEn;                 /* Range:[0, 1]; enable qpmap */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp ,can not be larger than u32MaxIQp */
} OT_MAPI_VENC_H264VbrParam;

/* The param of H264e avbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100]; Indicates the ratio of the current bit rate to
                                            the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* Range:[1, 100] ; the min ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_U32  maxIprop;                /* Range:[1, 100] ; the max ratio of i frame and p frame */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; max number of re-encode times */
    TD_BOOL qpMapEn;                 /* Range:[0, 1]; enable qpmap */

    TD_S32  minStillPercent;         /* Range:[5, 100]; the min percent of target bitrate for still scene */
    TD_U32  maxStillQP;              /* Range:[0, 51]; the max QP value of I frame for still scene, can not be
                                            smaller than u32MinIQp and can not be larger than su32MaxIQp */
    TD_U32  minStillPSNR;            /* reserved,Invalid member currently */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */
    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  motionSensitivity;       /* Range:[0, 100]; Motion Sensitivity */
} OT_MAPI_VENC_H264AvbrParam;

/* The param of H264e qvbr */
typedef struct {
    TD_U32  minIprop;               /* Range:[1, 100]; the min ratio of i frame and p frame */
    TD_U32  maxIprop;               /* Range:[1, 100] ;the max ratio of i frame and p frame,
                                           can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;       /* Range:[0, 3];max number of re-encode times [0, 3] */
    TD_BOOL qpMapEn;                /* Range:[0, 1]; enable qpmap */

    TD_U32  maxQp;                  /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                  /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                 /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                 /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_S32  bitPercentUL;           /* Range:[30, 180]; Indicate the ratio of bitrate  upper limit */
    TD_S32  bitPercentLL;           /* Range:[30, 180]; Indicate the ratio of bitrate  lower limit,
                                           can not be larger than s32BitPercentUL */
    TD_S32  psnrFluctuateUL;        /* Range:[18, 40]; Reduce the target bitrate
                                           when the value of psnr approch the upper limit */
    TD_S32  psnrFluctuateLL;        /* Range:[18, 40]; Increase the target bitrate when the value of psnr
                                           approch the lower limit, can not be larger than s32PsnrFluctuateUL */
} OT_MAPI_VENC_H264QvbrParam;

/* The param of H264e cvbr */
typedef struct {
    TD_U32  minIprop;                /* Range:[1, 100] ; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* Range:[1, 100] ; the max ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; max number of re-encode times */
    TD_BOOL qpMapEn;                 /* Range:[0, 1]; enable qpmap */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  maxQpDelta;              /* Range:[0, 4];Difference between FrameLevelMaxQp and MaxQp,
                                            FrameLevelMaxQp = MaxQp(or MaxIQp) - MaxQpDelta  */

    TD_U32  extraBitPercent;         /* Range:[0, 1000];the extra bits that can be allocated
                                            when the actual bitrate goes above the target bitrate */
    TD_U32  longTermStatTimeUnit;    /* Range:[1, 1800]; the time unit of LongTermStatTime,
                                            the unit is senconds(s) */
} OT_MAPI_VENC_H264CvbrParam;

/* The param of mjpege cbr */
typedef struct {
    TD_U32  maxQfactor;               /* Range:[1, 99]; the max Qfactor value */
    TD_U32  minQfactor;               /* Range:[1, 99]; the min Qfactor value,
                                             can not be larger than u32MaxQfactor */
} OT_MAPI_VENC_MjpegCbrParam;

/* The param of mjpege vbr */
typedef struct {
    TD_S32 changePos;                 /* Range:[50, 100]; Indicates the ratio of the current bit rate to
                                             the maximum bit rate when the Qfactor value starts to be adjusted */
    TD_U32 maxQfactor;                /* Range:[1, 99]; max image quailty allowed */
    TD_U32 minQfactor;                /* Range:[1, 99]; min image quality allowed,
                                             can not be larger than u32MaxQfactor */
} OT_MAPI_VENC_MjpegVbrParam;

/* qpmap mode */
typedef enum {
    OT_MAPI_VENC_RC_QPMAP_MODE_MEANQP = 0,
    OT_MAPI_VENC_RC_QPMAP_MODE_MINQP,
    OT_MAPI_VENC_RC_QPMAP_MODE_MAXQP,

    OT_MAPI_VENC_RC_QPMAP_MODE_BUTT,
} OT_MAPI_VENC_RcQpMapMode;

/* The param of h265e cbr */
typedef struct {
    TD_U32  minIprop;                   /* Range:[1, 100]; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                   /* Range:[1, 100];the max ratio of i frame and p frame,
                                               can not be smaller than u32MinIprop */
    TD_U32  maxQp;                      /* Range:[0, 51];the max QP value */
    TD_U32  minQp;                      /* Range:[0, 51];the min QP value ,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                     /* Range:[0, 51];max qp for i frame */
    TD_U32  minIQp;                     /* Range:[0, 51];min qp for i frame,can not be larger than u32MaxIQp */
    TD_S32  maxReEncodeTimes;           /* Range:[0, 3]; Range:max number of re-encode times */
    TD_BOOL qpMapEn;                    /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode; /* Qpmap Mode */
} OT_MAPI_VENC_H265CbrParam;

/* The param of h265e vbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100];Indicates the ratio of the current bit rate
                                            to the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* [1, 100]the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100]the max ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; Range:max number of re-encode times */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp ,can not be larger than maxIQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than minIQp */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap flag */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */
} OT_MAPI_VENC_H265VbrParam;

/* The param of h265e avbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100];Indicates the ratio of the current bit rate to
                                            the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* [1, 100]the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100]the max ratio of i frame and p frame,
                                            can not be smaller than minIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; Range:max number of re-encode times */

    TD_S32  minStillPercent;         /* Range:[5, 100]; the min percent of target bitrate for still scene */
    TD_U32  maxStillQP;              /* Range:[0, 51]; the max QP value of I frame for still scene, can not be
                                            smaller than u32MinIQp and can not be larger than maxIQp */
    TD_U32  minStillPSNR;            /* reserved */

    TD_U32  maxQp;                   /* Range:[0, 51];the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51];the min P B qp,can not be larger than maxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51];the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51];the min I qp,can not be larger than maxIQp */

    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  motionSensitivity;       /* Range:[0, 100]; Motion Sensitivity */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */
} OT_MAPI_VENC_H265AvbrParam;

typedef struct {
    TD_U32  minIprop;                /* [1, 100];the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100];the max ratio of i frame and p frame,
                                            can not be smaller than minIprop */
    TD_S32  maxReEncodeTimes;        /* [0, 3]; max number of re-encode times [0, 3] */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_S32  bitPercentUL;            /* Range:[30, 180]; Indicate the ratio of bitrate  upper limit */
    TD_S32  bitPercentLL;            /* Range:[30, 180]; Indicate the ratio of bitrate  lower limit,
                                            can not be larger than s32BitPercentUL */
    TD_S32  psnrFluctuateUL;         /* Range:[18, 40];  Reduce the target bitrate
                                            when the value of psnr approch the upper limit */
    TD_S32  psnrFluctuateLL;         /* Range:[18, 40];  Increase the target bitrate when the value of psnr
                                            approch the lower limit,can not be larger than s32PsnrFluctuateUL */
} OT_MAPI_VENC_H265QvbrParam;

typedef struct {
    TD_U32  minIprop;                /* Range:[1, 100] ; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* Range:[1, 100] ; the max ratio of i frame and p frame,
    can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; max number of re-encode times */
    TD_BOOL qpMapEn;
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  maxQpDelta;              /* Range:[0, 4];Difference between FrameLevelMaxQp and MaxQp,
                                            FrameLevelMaxQp = MaxQp(or MaxIQp) - MaxQpDelta  */

    TD_U32  extraBitPercent;         /* Range:[0, 1000];the extra ratio of bitrate that can be allocated
                                            when the actual bitrate goes above the long-term target bitrate */
    TD_U32  longTermStatTimeUnit;    /* Range:[1, 1800]; the time unit of LongTermStatTime,
                                            the unit is senconds(s) */
} OT_MAPI_VENC_H265CvbrParam;

/* The param of svac3e cbr */
typedef struct {
    TD_U32  minIprop;                   /* Range:[1, 100]; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                   /* Range:[1, 100];the max ratio of i frame and p frame,
                                               can not be smaller than u32MinIprop */
    TD_U32  maxQp;                      /* Range:[0, 51];the max QP value */
    TD_U32  minQp;                      /* Range:[0, 51];the min QP value ,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                     /* Range:[0, 51];max qp for i frame */
    TD_U32  minIQp;                     /* Range:[0, 51];min qp for i frame,can not be larger than u32MaxIQp */
    TD_S32  maxReEncodeTimes;           /* Range:[0, 3]; Range:max number of re-encode times */
    TD_BOOL qpMapEn;                    /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode; /* Qpmap Mode */
} OT_MAPI_VENC_SVAC3CbrParam;

/* The param of svac3e vbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100];Indicates the ratio of the current bit rate
                                            to the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* [1, 100]the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100]the max ratio of i frame and p frame,
                                            can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; Range:max number of re-encode times */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp ,can not be larger than maxIQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than minIQp */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap flag */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */
} OT_MAPI_VENC_SVAC3VbrParam;

/* The param of svac3e avbr */
typedef struct {
    TD_S32  changePos;               /* Range:[50, 100];Indicates the ratio of the current bit rate to
                                            the maximum bit rate when the QP value starts to be adjusted */
    TD_U32  minIprop;                /* [1, 100]the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100]the max ratio of i frame and p frame,
                                            can not be smaller than minIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; Range:max number of re-encode times */

    TD_S32  minStillPercent;         /* Range:[5, 100]; the min percent of target bitrate for still scene */
    TD_U32  maxStillQP;              /* Range:[0, 51]; the max QP value of I frame for still scene, can not be
                                            smaller than u32MinIQp and can not be larger than maxIQp */
    TD_U32  minStillPSNR;            /* reserved */

    TD_U32  maxQp;                   /* Range:[0, 51];the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51];the min P B qp,can not be larger than maxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51];the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51];the min I qp,can not be larger than maxIQp */

    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  motionSensitivity;       /* Range:[0, 100]; Motion Sensitivity */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */
} OT_MAPI_VENC_SVAC3AvbrParam;

typedef struct {
    TD_U32  minIprop;                /* [1, 100];the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* [1, 100];the max ratio of i frame and p frame,
                                            can not be smaller than minIprop */
    TD_S32  maxReEncodeTimes;        /* [0, 3]; max number of re-encode times [0, 3] */

    TD_BOOL qpMapEn;                      /* Range:[0, 1]; enable qpmap */
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_S32  bitPercentUL;            /* Range:[30, 180]; Indicate the ratio of bitrate  upper limit */
    TD_S32  bitPercentLL;            /* Range:[30, 180]; Indicate the ratio of bitrate  lower limit,
                                            can not be larger than s32BitPercentUL */
    TD_S32  psnrFluctuateUL;         /* Range:[18, 40];  Reduce the target bitrate
                                            when the value of psnr approch the upper limit */
    TD_S32  psnrFluctuateLL;         /* Range:[18, 40];  Increase the target bitrate when the value of psnr
                                            approch the lower limit,can not be larger than s32PsnrFluctuateUL */
} OT_MAPI_VENC_SVAC3QvbrParam;

typedef struct {
    TD_U32  minIprop;                /* Range:[1, 100] ; the min ratio of i frame and p frame */
    TD_U32  maxIprop;                /* Range:[1, 100] ; the max ratio of i frame and p frame,
    can not be smaller than u32MinIprop */
    TD_S32  maxReEncodeTimes;        /* Range:[0, 3]; max number of re-encode times */
    TD_BOOL qpMapEn;
    OT_MAPI_VENC_RcQpMapMode qpMapMode;   /* Qpmap Mode */

    TD_U32  maxQp;                   /* Range:[0, 51]; the max P B qp */
    TD_U32  minQp;                   /* Range:[0, 51]; the min P B qp,can not be larger than u32MaxQp */
    TD_U32  maxIQp;                  /* Range:[0, 51]; the max I qp */
    TD_U32  minIQp;                  /* Range:[0, 51]; the min I qp,can not be larger than u32MaxIQp */

    TD_U32  minQpDelta;              /* Range:[0, 4];Difference between FrameLevelMinQp and MinQp,
                                            FrameLevelMinQp = MinQp(or MinIQp) + MinQpDelta  */
    TD_U32  maxQpDelta;              /* Range:[0, 4];Difference between FrameLevelMaxQp and MaxQp,
                                            FrameLevelMaxQp = MaxQp(or MaxIQp) - MaxQpDelta  */

    TD_U32  extraBitPercent;         /* Range:[0, 1000];the extra ratio of bitrate that can be allocated
                                            when the actual bitrate goes above the long-term target bitrate */
    TD_U32  longTermStatTimeUnit;    /* Range:[1, 1800]; the time unit of LongTermStatTime,
                                            the unit is senconds(s) */
} OT_MAPI_VENC_SVAC3CvbrParam;

typedef struct {
    TD_BOOL detectSceneChange;         /* Range:[0, 1]; enable detect scene change. */
    TD_BOOL adaptiveInsertIDRFrame;    /* Range:[0, 1]; enable a daptive insertIDR frame. */
} OT_MAPI_VENC_SceneChangeDetect;

/* The param of rc */
typedef struct {
    TD_U32 thrdI[OT_MAPI_VENC_TEXTURE_THRESHOLD_SIZE]; /* Range:[0, 255]; Mad threshold for controlling
                                                the macroblock-level bit rate of I frames */
    TD_U32 thrdP[OT_MAPI_VENC_TEXTURE_THRESHOLD_SIZE]; /* Range:[0, 255]; Mad threshold for controlling
                                                the macroblock-level bit rate of P frames */
    TD_U32 thrdB[OT_MAPI_VENC_TEXTURE_THRESHOLD_SIZE];   /* Range:[0, 255]; Mad threshold for controlling
                                                the macroblock-level bit rate of B frames */
    TD_U32 directionThrd;                /* Range:[0, 16]; The direction for controlling
                                                the macroblock-level bit rate */
    TD_U32 rowQpDelta;                   /* Range:[0, 10];the start QP value of each macroblock row
                                                relative to the start QP value */
    TD_S32 firstFrameStartQp;            /* Range:[-1, 51];Start QP value of the first frame */
    OT_MAPI_VENC_SceneChangeDetect sceneChangeDetect;
    union {
        OT_MAPI_VENC_H264CbrParam     h264CbrParam;
        OT_MAPI_VENC_H264VbrParam     h264VbrParam;
        OT_MAPI_VENC_H264AvbrParam    h264AvbrParam;
        OT_MAPI_VENC_H264QvbrParam    h264QvbrParam;
        OT_MAPI_VENC_H264CvbrParam    h264CvbrParam;
        OT_MAPI_VENC_H265CbrParam     h265CbrParam;
        OT_MAPI_VENC_H265VbrParam     h265VbrParam;
        OT_MAPI_VENC_H265AvbrParam    h265AvbrParam;
        OT_MAPI_VENC_H265QvbrParam    h265QvbrParam;
        OT_MAPI_VENC_H265CvbrParam    h265CvbrParam;
        OT_MAPI_VENC_SVAC3CbrParam     svac3CbrParam;
        OT_MAPI_VENC_SVAC3VbrParam     svac3VbrParam;
        OT_MAPI_VENC_SVAC3AvbrParam    svac3AvbrParam;
        OT_MAPI_VENC_SVAC3QvbrParam    svac3QvbrParam;
        OT_MAPI_VENC_SVAC3CvbrParam    svac3CvbrParam;
        OT_MAPI_VENC_MjpegCbrParam    mjpegCbrParam;
        OT_MAPI_VENC_MjpegVbrParam    mjpegVbrParam;
    };
} OT_MAPI_VENC_RcParam;

/* venc mode type */
typedef enum {
    OT_MAPI_VENC_INTRA_REFRESH_ROW = 0,                      /* Line mode */
    OT_MAPI_VENC_INTRA_REFRESH_COLUMN,                       /* Column mode */
    OT_MAPI_VENC_INTRA_REFRESH_BUTT
} OT_MAPI_VENC_IntraRefreshMode;

/* the param of the intra refresh */
typedef struct {
    TD_BOOL                        refreshEnable;    /* Range:[0, 1]; intra refresh enable,
                                                        TD_TRUE:enable, TD_FALSE:diable, default value:TD_FALSE */
    OT_MAPI_VENC_IntraRefreshMode  intraRefreshMode; /* The mode of intra refresh */
    TD_U32                         refreshNum;       /* Number of rows/column to be refreshed
                                                        during each I macroblock refresh */
    TD_U32                         reqIQp;           /* Range:[0, 51]; QP value of the I frame */
} OT_MAPI_VENC_IntraRefresh;

/* the param of the venc frame rate */
typedef struct {
    /* Range:[0, 1];    Hierarchical QP enable */
    TD_BOOL     hierarchicalQpEn;
    /* Range:[-10, 10]; QP delta of the frames at each layer relative to the P-frame at layer 0 */
    TD_S32      hierarchicalQpDelta[OT_MAPI_VENC_HIERARCHICAL_QP_NUM];
    /* Range:[0, 5];    Number of frames at each layer */
    TD_S32      hierarchicalFrameNum[OT_MAPI_VENC_HIERARCHICAL_QP_NUM];
} OT_MAPI_VENC_HierarchicalQp;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_VENC_ADAPT_DEFINE_H__ */
