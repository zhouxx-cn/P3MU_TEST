/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_comm_define.h
 * @brief   comm module
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_COMM_DEFINE_H__
#define __OT_MAPI_COMM_DEFINE_H__

#include <pthread.h>
#include "ot_mapi_comm_adapt_define.h"
#include "ot_mapi_errno.h"


#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */


/** \addtogroup     COMM */
/** @{ */ /** <!-- [COMM] */

#define MAPI_MUTEX_INIT_LOCK(mutex)                  \
    do {                                        \
        (void)pthread_mutex_init(&(mutex), NULL); \
    } while (0)

#define MAPI_MUTEX_LOCK(mutex)                 \
    do {                                  \
        (void)pthread_mutex_lock(&(mutex)); \
    } while (0)

#define MAPI_MUTEX_UNLOCK(mutex)                 \
    do {                                    \
        (void)pthread_mutex_unlock(&(mutex)); \
    } while (0)

#define MAPI_MUTEX_DESTROY(mutex)                 \
    do {                                     \
        (void)pthread_mutex_destroy(&(mutex)); \
    } while (0)

#define MAPI_UNUSED(x) (void)(x)

/* VCAP attribute range */
#ifdef __HI3516CV610__
#define OT_MAPI_VCAP_MAX_DEV_NUM          2
#else
#define OT_MAPI_VCAP_MAX_DEV_NUM          4
#endif

#if defined (__HI3516DV500__) || defined (__HI3519DV500__)
#define OT_MAPI_VCAP_MAX_PIPE_NUM         7
#elif defined (__HI3516CV610__)
#define OT_MAPI_VCAP_MAX_PIPE_NUM         2
#else
#define OT_MAPI_VCAP_MAX_PIPE_NUM         4
#endif
#define OT_MAPI_VCAP_PIPE_MAX_CHN_NUM          1
#define OT_MAPI_VCAP_DEV_SENSOR_MAX_NUM        4
#define OT_MAPI_VCAP_STITCH_MAX_GROUP_NUM      4 /* not valid */
#define OT_MAPI_VCAP_MAX_EXT_DATA_TYPE_NUM   3

/* VPROC attribute range */
#define OT_MAPI_VPROC_STITCH_PIPE_MAX_NUM         4
#define OT_MAPI_VPROC_STITCH_SPLIT_PIPE_NUM       4
#define OT_MAPI_VPROC_STITCH_SPLIT_NUM            2
#define OT_MAPI_VPROC_STITCH_CUBE_MAP_SURFACE_NUM 6
#ifdef __HI3516CV610__
#define OT_MAPI_VPROC_PHY_VPORT_MAX_NUM           3
#else
#define OT_MAPI_VPROC_PHY_VPORT_MAX_NUM           4
#endif
#if defined (__SS928V100__)
#define OT_MAPI_VPROC_EXT_VPORT_MAX_NUM           8
#define OT_MAPI_VPROC_VPSS_MAX_NUM                128 /* OT_VPSS_MAX_GRP_NUM */
#elif defined (__HI3516CV610__)
#define OT_MAPI_VPROC_EXT_VPORT_MAX_NUM           2
#define OT_MAPI_VPROC_VPSS_MAX_NUM                6 /* OT_VPSS_MAX_GRP_NUM */
#else
#define OT_MAPI_VPROC_EXT_VPORT_MAX_NUM           4
#define OT_MAPI_VPROC_VPSS_MAX_NUM                16 /* OT_VPSS_MAX_GRP_NUM */
#endif

/* the maximum number of professional snap */
#define OT_MAPI_PRO_MAX_FRAME_NUM     8
/* the maximum number of normal snap */
#define OT_MAPI_NORMAL_MAX_FRAME_NUM 0xFFFFFFFF
#define OT_MAPI_VCAP_OSD_MAX_NUM     4

/* VPROC attribute range */
#define OT_MAPI_VPROC_STITCH_MAX_NUM      32
#define OT_MAPI_VPROC_STITCH_PORT_MAX_NUM 2
#define OT_MAPI_VPROC_OSD_MAX_NUM   4

/* VENC attribute range */
#define OT_MAPI_VENC_MAX_CHN_NUM      8
#define OT_MAPI_VENC_CALLBACK_MAX_NUM 5
#define OT_MAPI_VENC_OSD_MAX_NUM      8

/* DISP attribute range */
#define OT_MAPI_DISP_OSD_MAX_NUM 1
/* HDMI attribute range */
#define OT_MAPI_HDMI_MAX_NUM 1

/* VDEC attribute range */
#define OT_MAPI_VDEC_MAX_NUM 8

/* OSD attribute range */
/** Maximum OSD Count */
#define OT_MAPI_OSD_MAX_CNT  (16)

/** Maximum Display Count for Each OSD */
#define OT_MAPI_OSD_MAX_DISP_CNT (4)

/* audio attribute range */
#define OT_MAPI_AIO_MAX_POINT_PER_FRAME 2048

#define OT_MAPI_ACAP_CHN_MAX_NUM 2

#define OT_MAPI_AENC_CHN_MAX_NUM          2
#define OT_MAPI_AENC_CHN_CALLBACK_MAX_NUM 5

#define OT_MAPI_AO_MIN_GAIN                   (-121)
#define OT_MAPI_AO_MAX_GAIN                   6
#define OT_MAPI_AO_MAX_SUPPORT_SAMPLERATE_NUM 3

#define OT_MAPI_MODE_NAME_LEN 8

#define OT_IPCMSG_PORT_MPP 1

#ifndef OT_INVALID_HANDLE
#define OT_INVALID_HANDLE (-1)
#endif

#ifndef OT_INVALID_VALUE
#define OT_INVALID_VALUE  (-1)
#endif

/* pthread  name lenght */
#define OT_MAPI_PTHREAD_NAME_LEN   16

/** String OSD Maximum Length */
#define OT_MAPI_MAX_STR_LEN        64

#define OT_MAPI_SYS_ESAFEFUNC_OPERATE_FAIL    \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_SYS, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SAFEFUNC_OPERATE_FAIL)

#define OT_MAPI_SYS_ARRAY_OUT_BOUNDS          \
        OT_MAPI_DEF_ERR(OT_MAPI_MOD_SYS, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ARRAY_OUT_BOUNDS)

#define OT_MAPI_SYS_VALUE_OVERFLOW            \
OT_MAPI_DEF_ERR(OT_MAPI_MOD_SYS, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_VALUE_OVERFLOW)

typedef enum {
    OT_MAPI_MOD_SYS = 0,
    OT_MAPI_MOD_VCAP,
    OT_MAPI_MOD_VPROC,
    OT_MAPI_MOD_VENC,
    OT_MAPI_MOD_ACAP,
    OT_MAPI_MOD_AENC,
    OT_MAPI_MOD_AO,
    OT_MAPI_MOD_DISP,
    OT_MAPI_MOD_HDMI,
    OT_MAPI_MOD_ADEC,
    OT_MAPI_MOD_VDEC,
    OT_MAPI_MOD_OSD,
    OT_MAPI_MOD_VGS,
    OT_MAPI_MOD_BUTT,
} OT_MAPI_ModuleId;

typedef enum {
    OT_MAPI_PAYLOAD_TYPE_H264,
    OT_MAPI_PAYLOAD_TYPE_H265,
    OT_MAPI_PAYLOAD_TYPE_MJPEG,
    OT_MAPI_PAYLOAD_TYPE_JPEG,
    OT_MAPI_PAYLOAD_TYPE_AAC,
    OT_MAPI_PAYLOAD_TYPE_G711A,
    OT_MAPI_PAYLOAD_TYPE_G711U,
    OT_MAPI_PAYLOAD_TYPE_MP3,
    OT_MAPI_PAYLOAD_TYPE_LPCM,
    OT_MAPI_PAYLOAD_TYPE_SVAC3,
    OT_MAPI_PAYLOAD_TYPE_BUTT
} OT_MAPI_PayloadType;

typedef enum {
    OT_MAPI_FRAME_DATA_TYPE_RAW,
    OT_MAPI_FRAME_DATA_TYPE_YUV,
    OT_MAPI_FRAME_DATA_TYPE_BUTT
} OT_MAPI_FrameDataType;

/* Frame supplemental information */
typedef struct {
    OT_MAPI_FrameDataType frameDataType;
    TD_U32 width;
    TD_U32 height;
    OT_MAPI_PixelFormat pixelFormat;
    OT_MAPI_VideoFormat videoFormat;
    OT_MAPI_CompressMode compressMode;
    TD_U64 phyAddr[OT_MAPI_FRAME_DATA_ADDR_NUM];
    TD_U64 virAddr[OT_MAPI_FRAME_DATA_ADDR_NUM];
    TD_U32 stride[OT_MAPI_FRAME_DATA_ADDR_NUM];
    OT_MAPI_VideoField field;
    TD_U64 headerPhysAddr[OT_MAPI_FRAME_DATA_ADDR_NUM];
    TD_U64 headeVirtAddr[OT_MAPI_FRAME_DATA_ADDR_NUM];
    TD_U32 headeStride[OT_MAPI_FRAME_DATA_ADDR_NUM];
    OT_MAPI_DynamicRange dynamicRange;
    OT_MAPI_ColorGamut   colorGamut;
    TD_U32 modId;
    TD_U32 timeRef;
    TD_U32 frameFlag;
    TD_U64 pts;
    TD_U32 poolId;

    OT_MAPI_VideoSupplement videoSupplement;
} OT_MAPI_FrameData;

typedef enum {
    OT_MAPI_AUDIO_FORMAT_AACLC = 0, /* AAC-LC format  */
    OT_MAPI_AUDIO_FORMAT_G711A,     /* G711A format  */
    OT_MAPI_AUDIO_FORMAT_G711U,     /* G711U format  */
    OT_MAPI_AUDIO_FORMAT_MP3,       /* MP3 format  */
    OT_MAPI_AUDIO_FORMAT_LPCM,      /* LPCM format  */
    OT_MAPI_AUDIO_FORMAT_OPUS,      /* NOT SUPPORT NOW ! */
    OT_MAPI_AUDIO_FORMAT_BUTT
} OT_MAPI_AUDIO_Format;

typedef enum {
    OT_MAPI_SYS_VB = 0, /* need vb */
    OT_MAPI_SYS_AUDIO,
} OT_MAPI_SYS_CMD;

/** media config param */
typedef struct {
    OT_MAPI_SYS_ViVpssMode viVpssMode;
    OT_MAPI_SYS_VbConfig vbConfig;
} OT_MAPI_SYS_MediaConfig;

/** the param of the venc mod */
typedef struct {
    TD_U32 h264ELowPowerMode; /* <H264e low power consumption mode Range:[0,2]; */
    TD_U32 h265ELowPowerMode; /* <H265e low power consumption mode Range:[0,2]; */
    TD_U32 svac3ELowPowerMode; /* <SVA3e low power consumption mode Range:[0,2]; */
} OT_MAPI_SYS_VencModeParam;

/** the param of the isp mod */
typedef struct {
    TD_BOOL ispSetModPara;
    TD_BOOL quickStart;
    TD_BOOL intBotHalf;
} OT_MAPI_IspParamMode;

/** media init attribute */
typedef struct {
    OT_MAPI_SYS_MediaConfig mediaConfig;
    OT_MAPI_SYS_VencModeParam vencModPara;
    OT_MAPI_IspParamMode ispModPara;
} OT_MAPI_SYS_MediaAttr;

/********** audio attr ********/
/** talk vqe config */
typedef struct {
    TD_U32 openMask;
} OT_MAPI_AUDIO_TalkVqeAttr;

/** ao vqe config */
typedef struct {
    TD_U32                  openMask;
} OT_MAPI_AUDIO_AoVqeAttr;

/** vqe config */
typedef struct {
    OT_MAPI_AUDIO_TalkVqeAttr talkVqeAttr;
    OT_MAPI_AUDIO_AoVqeAttr   aoVqeAttr;
} OT_MAPI_AUDIO_VqeAttr;

typedef TD_S32 (*OT_MAPI_SYS_GetFontModCB)(const TD_CHAR* character, TD_U8** fontMod, TD_S32* fontModLen);

/* OSD Fonts Lib */
typedef struct {
    /* OSD Lib Font Size, in pixel */
    TD_U32 fontWidth;
    TD_U32 fontHeight;
    OT_MAPI_SYS_GetFontModCB getFontModCB;
} OT_MAPI_SYS_FontAttr;

typedef struct {
    TD_CHAR str[OT_MAPI_MAX_STR_LEN];
    OT_MAPI_Size  fontSize;
    TD_U32  bgColor;
} OT_MAPI_StrContent;

/** @} */ /** <!-- ==== COMM End ==== */
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_COMM_DEFINE_H__ */

