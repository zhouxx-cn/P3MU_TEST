/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_venc_define.h
 * @brief   venc module
 * @date  2019-3-26
 */
#ifndef OT_VENC_DEFINE_H
#define OT_VENC_DEFINE_H

#include "ot_mapi_comm_define.h"
#include "ot_mapi_venc_adapt_define.h"
#include "ot_mapi_errno.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* pack number of video encoder */
#define OT_MAPI_VENC_PACK_NUM (2)

/* max pack count of video encoder frame */
#define OT_MAPI_VENC_MAX_FRAME_PACKCOUNT (6)

/* limitless count of video encoder frame */
#define OT_MAPI_VENC_LIMITLESS_FRAME_COUNT (-1)

/* max count of video encoder frame */
#define OT_MAPI_VENC_MAX_FRAME_RATE (240)

/* error code for venc */
#define OT_MAPI_VENC_EHANDLE_ILLEGAL \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_CHNID)
#define OT_MAPI_VENC_EILLEGAL_PARAM \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
#define OT_MAPI_VENC_EEXIST      OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_EXIST)
#define OT_MAPI_VENC_EUNEXIST    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_UNEXIST)
#define OT_MAPI_VENC_ENULL_PTR   OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
#define OT_MAPI_VENC_ENOT_PERM   OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
#define OT_MAPI_VENC_ENOMEM      OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOMEM)
#define OT_MAPI_VENC_ENOT_INITED OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
#define OT_MAPI_VENC_EBUF_EMPTY  OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_BUF_EMPTY)
#define OT_MAPI_VENC_EBUSY       OT_MAPI_DEF_ERR(OT_MAPI_MOD_VENC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_BUSY)

/* the attribute of H264 video encoder */
typedef struct {
    // to be extend
} OT_MAPI_VENC_H264Attr;

/* the attribute of H265 video encoder */
typedef struct {
    // to be extend
} OT_MAPI_VENC_H265Attr;

/* the attribute of SVAC3 video encoder */
typedef struct {
    // to be extend
} OT_MAPI_VENC_SVAC3Attr;

/* the attribute of JPEG encoder */
typedef struct {
    TD_BOOL                enableDCF;           /* <support dcf */
    OT_MAPI_VENC_MpfConfig mpfAttr;             /* <config of mpf */
    TD_U32 qfactor;                             /* <[1, 99] */
    OT_MAPI_VENC_PicReceiveMode receiveMode;    /* <onfig the receive mode */
    OT_MAPI_VENC_JpegEncodeMode jpegEncodeMode; /* <Jpeg snap mode */
} OT_MAPI_VENC_JpegAttr;

/* the attribute of JPEG encoder */
typedef struct {
} OT_MAPI_VENC_MjpegAttr;

/* the scene mode */
typedef enum {
    OT_MAPI_VENC_SCENE_MODE_NORMAL, /* <normal scene mode */
    OT_MAPI_VENC_SCENE_MODE_DV,     /* <dv scene mode */
    OT_MAPI_VENC_SCENE_MODE_CAR,    /* <car scene mode */
    OT_MAPI_VENC_SCENE_MODE_BUTT,
} OT_MAPI_VENC_SceneMode;

/* the attribute of encoder type */
typedef struct {
    OT_MAPI_PayloadType type;             /* <the type of payload */
    TD_U32 width;                         /* <width of a picture to be encoded, in pixel */
    TD_U32 height;                        /* <height of a picture to be encoded, in pixel */
    TD_U32 bufSize;                       /* <stream buffer size */
    TD_U32 profile;                       /* <H.264:   0: baseline; 1:MP; 2:HP;
                                                 H.265:   0:MP;
                                                 Jpege/MJpege:   0:Baseline */
    OT_MAPI_VENC_SceneMode sceneMode;     /* <scene mode */
    TD_BOOL byFrame;                      /* mode: TD_FALSE:slice TD_TRUE:frame */
    union {
        OT_MAPI_VENC_H264Attr h264EAttr;  /* <attributes of H264E */
        OT_MAPI_VENC_H265Attr h265EAttr;  /* <attributes of H265E */
        OT_MAPI_VENC_SVAC3Attr svac3EAttr;  /* <attributes of SVAC3E */
        OT_MAPI_VENC_JpegAttr jpegAttr;  /* <attributes of jpeg  */
        OT_MAPI_VENC_MjpegAttr mjpegAttr; /* <attributes of Mjpeg */
    };
} OT_MAPI_VENC_PayloadTypeAttr;

/* the rate control mode */
typedef enum {
    OT_MAPI_VENC_RC_MODE_CBR,  /* <constant bit rate */
    OT_MAPI_VENC_RC_MODE_VBR,  /* <variable bit rate */
    OT_MAPI_VENC_RC_MODE_QVBR, /* <quality variable bit rate */
    OT_MAPI_VENC_RC_MODE_CVBR, /* <constrained variable bit rate */
    OT_MAPI_VENC_RC_MODE_AVBR, /* <Adaptive variable bit rate */
    OT_MAPI_VENC_RC_MODE_BUTT,
} OT_MAPI_VENC_RcMode;


/* the attribute of rate control */
typedef struct {
    OT_MAPI_VENC_RcMode rcMode; /* <the type of rc */
    union {
        OT_MAPI_VENC_CbrAttr cbrAttr;   /* <attributes of cbr */
        OT_MAPI_VENC_VbrAttr vbrAttr;   /* <attributes of vbr */
        OT_MAPI_VENC_QvbrAttr qvbrAttr; /* <attributes of qvbr */
        OT_MAPI_VENC_CvbrAttr cvbrAttr; /* <attributes of cvbr */
        OT_MAPI_VENC_AvbrAttr avbrAttr; /* <attributes of avbr */
    };
} OT_MAPI_VENC_RcAttr;

/* the attribute of video encode */
typedef struct {
    OT_MAPI_VENC_PayloadTypeAttr payloadTypeAttr; /* <the attribute of video encoder type */
    OT_MAPI_VENC_RcAttr rcAttr;              /* <the attribute of rate  ctrl */
} OT_MAPI_VENC_Attr;

/* the data type of video encode */
typedef struct {
    OT_MAPI_PayloadType payloadType;            /* <H.264/H.265/JPEG/MJPEG */
    union {
        OT_MAPI_VENC_H264ENaluType h264EType;   /* <H264E NALU types */
        OT_MAPI_VENC_H265ENaluType h265EType;   /* <H265E NALU types */
        OT_MAPI_VENC_SVAC3ENaluType svac3EType;   /* <SVAC3E NALU types */
        OT_MAPI_VENC_JpegPackType  jpegType;    /* <JPEGE PACK types */
    };
} OT_MAPI_VENC_DataType;

/* the data pack of video encode */
typedef struct {
    TD_U64 phyAddr[OT_MAPI_VENC_PACK_NUM]; /* <the physics address of stream */
    TD_U8 *virAddr[OT_MAPI_VENC_PACK_NUM];    /* <the virtual address of stream */
    TD_U32 len[OT_MAPI_VENC_PACK_NUM];     /* <the length of stream */
    TD_U64 timeStamp;                             /* <time stamp */
    OT_MAPI_VENC_DataType dataType;       /* <the type of stream */
    TD_U32 offset;                          /* <the offset between the Valid data and the start address */
} OT_MAPI_VENC_DataPackAttr;

/* the stream information of video encode */
typedef struct {
    OT_MAPI_VENC_RefType refType; /* <Type of encoded frames in advanced frame skipping reference mode */
    TD_U32 startQp;            /* <the start Qp of encoded frames */
} OT_MAPI_VENC_StreamInfo;

/* the data of video encode */
typedef struct {
    OT_MAPI_VENC_DataPackAttr dataPack[OT_MAPI_VENC_MAX_FRAME_PACKCOUNT]; /* <stream pack attribute */
    TD_U32 packCount;                                                     /* <the pack number of one frame stream */
    TD_U32 seq;                                                           /* <the list number of stream */
    TD_BOOL endOfStream;                                                  /* <frame end flag */
    OT_MAPI_VENC_StreamInfo streamInfo;                                   /* <stream info attribute */
} OT_MAPI_VENC_DataAttr;

typedef TD_S32 (*OT_MAPI_VENC_ProcData)(TD_HANDLE vencHdl, OT_MAPI_VENC_DataAttr *streamData,
    TD_VOID *privateData);

typedef struct {
    OT_MAPI_VENC_ProcData procDataCB;
    TD_VOID *privateData;
} OT_MAPI_VENC_CallBack;

typedef struct {
    TD_BOOL enabled;
    TD_U32 intervalTime; /* unit: ms */
    TD_U32 grpFrmNum; /* range: [1 - max framerate] */
} OT_MAPI_VENC_IntervalGetFrmInfo;

/* video encoder extend attribute command */
typedef enum {
    OT_MAPI_VENC_CMD_H264_RC_ATTR_EX,
    OT_MAPI_VENC_CMD_H265_RC_ATTR_EX,
    OT_MAPI_VENC_CMD_MJPEG_RC_ATTR_EX,
    OT_MAPI_VENC_CMD_GOP_MODE,
    OT_MAPI_VENC_CMD_INTRA_REFRESH,
    OT_MAPI_VENC_CMD_FRAME_RATE,
    OT_MAPI_VENC_CMD_HIERARCHICAL_QP,
    OT_MAPI_VENC_CMD_FRAMELOST_STRATEGY,
    OT_MAPI_VENC_CMD_INTERVAL_GETFRAME,
    OT_MAPI_VENC_CMD_SVAC3_RC_ATTR_EX,
    OT_MAPI_VENC_CMD_BUTT
} OT_MAPI_VENC_Cmd;

/* the gop mode */
typedef enum {
    OT_MAPI_VENC_GOPMODE_NORMALP = 0, /* <NORMALP */
    OT_MAPI_VENC_GOPMODE_DUALP = 1,   /* <DUALP */
    OT_MAPI_VENC_GOPMODE_SMARTP = 2,  /* <SMARTP */
    OT_MAPI_VENC_GOPMODE_BIPREDB = 3, /* <BIPREDB */
    OT_MAPI_VENC_GOPMODE_BUTT,
} OT_MAPI_VENC_GopMode;

/* the attribute of the gop */
typedef struct {
    OT_MAPI_VENC_GopMode gopMode;        /* <Encoding GOP type */
    union {
        OT_MAPI_VENC_NormalPGop normalP; /* <the attribute of the normalp */
        OT_MAPI_VENC_DualPGop   dualP;   /* <the attribute of the dualp */
        OT_MAPI_VENC_SmartPGop  smartP;  /* <the attribute of the smartp */
        OT_MAPI_VENC_BipredBGop bipredB; /* <the attribute of the bipredb */
    };
} OT_MAPI_VENC_GopAttr;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_VENC_DEFINE_H */
