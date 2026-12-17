/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_vproc_define.h
 * @brief   vproc module
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_VPROC_DEFINE_H__
#define __OT_MAPI_VPROC_DEFINE_H__

#include "ot_mapi_comm_adapt_define.h"
#include "ot_mapi_vproc_adapt_define.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_errno.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_MAPI_VPROC_ENULL_PTR      OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
#define OT_MAPI_VPROC_ENOTREADY \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
#define OT_MAPI_VPROC_EINVALID_DEVID \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_DEVID)
#define OT_MAPI_VPROC_EINVALID_CHNID \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_CHNID)
#define OT_MAPI_VPROC_EEXIST         OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_EXIST)
#define OT_MAPI_VPROC_EUNEXIST       OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_UNEXIST)
#define OT_MAPI_VPROC_ENOT_SUPPORT \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_SUPPORT)
#define OT_MAPI_VPROC_ENOT_PERM      OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
#define OT_MAPI_VPROC_ENOMEM         OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOMEM)
#define OT_MAPI_VPROC_ENOBUF         OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOBUF)
#define OT_MAPI_VPROC_EILLEGAL_PARAM \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
#define OT_MAPI_VPROC_EBUSY          OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_BUSY)
#define OT_MAPI_VPROC_EBUF_EMPTY     OT_MAPI_DEF_ERR(OT_MAPI_MOD_VPROC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_BUF_EMPTY)

typedef struct {
    TD_U32 maxWidth;
    TD_U32 maxHeight;
    OT_MAPI_FrameRateCtrl frameRateCtrl;
    OT_MAPI_PixelFormat pixelFormat;
    TD_BOOL isNrEn;
    OT_MAPI_VPROC_VpssNrAttr nrAttr;
} OT_MAPI_VPROC_VpssAttr;

typedef struct {
    TD_U32 width;
    TD_U32 height;
    TD_BOOL supportBufferShare;
    OT_MAPI_FrameRateCtrl frameRateCtrl;
    OT_MAPI_VideoFormat videoFormat;
    OT_MAPI_PixelFormat pixelFormat;
    OT_MAPI_CompressMode compressMode;
    OT_MAPI_AspectRatioAttr aspectRatio;
    OT_MAPI_VPROC_LowDelayInfo lowDelayInfo;
    TD_U32 vbPoolBlkCnt;
} OT_MAPI_VPROC_VportAttr;

typedef struct {
    TD_HANDLE bindPortHdl;
    TD_U32 width;
    TD_U32 height;
    OT_MAPI_FrameRateCtrl frameRateCtrl;
    OT_MAPI_VideoFormat videoFormat;
    OT_MAPI_PixelFormat pixelFormat;
    OT_MAPI_CompressMode compressMode;
    OT_MAPI_VPROC_LowDelayInfo lowDelayInfo;
    TD_U32 vbPoolBlkCnt;
} OT_MAPI_VPROC_ExtVportAttr;

/** vproc cmd list */
typedef enum {
    OT_MAPI_VPROC_CMD_PORT_MIRROR,
    OT_MAPI_VPROC_CMD_PORT_FLIP,
    OT_MAPI_VPROC_CMD_PORT_ROTATE,
    OT_MAPI_VPROC_CMD_PORT_LDC,
    OT_MAPI_VPROC_CMD_PORT_LDCV2,
    OT_MAPI_VPROC_CMD_PORT_LDCV3,
    OT_MAPI_VPROC_CMD_PORT_LDCV4,
    OT_MAPI_VPROC_CMD_PORT_GDC,
    OT_MAPI_VPROC_CMD_BUTT
} OT_MAPI_VPROC_Cmd;

/** VPROC_CMD_SetPortMirror,VPROC_CMD_GetPortMirror */
typedef struct {
    TD_BOOL enable;
} OT_MAPI_VPROC_MirrorAttr;

/** VPROC_CMD_SetPortFlip,VPROC_CMD_GetPortFlip */
typedef struct {
    TD_BOOL enable;
} OT_MAPI_VPROC_FlipAttr;

typedef struct {
    TD_BOOL enable;
    TD_U32 depth;
} OT_MAPI_VPROC_DumpYuvAttr;

typedef enum {
    OT_MAPI_VPROC_PHOTO_TYPE_HDR = 0x0,
    OT_MAPI_VPROC_PHOTO_TYPE_SFNR = 0x1,
    OT_MAPI_VPROC_PHOTO_TYPE_MFNR = 0x2,
    OT_MAPI_VPROC_PHOTO_TYPE_DE = 0x3,
    OT_MAPI_VPROC_PHOTO_TYPE_MFNR_DE = 0x4,
    OT_MAPI_VPROC_PHOTO_TYPE_BUTT
} OT_MAPI_VPROC_PhotoType;


typedef TD_S32 (*OT_MAPI_VPROC_BnrRawProcCB)(TD_HANDLE grpHdl, TD_HANDLE portHdl, OT_MAPI_FrameData *bnrRaw,
    TD_VOID *privateData);

typedef struct {
    OT_MAPI_VPROC_BnrRawProcCB procBnrCBfunc; /* dumo bnr raw callback function */
    TD_VOID *privateData;                 /* Private data of the callback functions and parameters */
} OT_MAPI_VPROC_DumpBnrRawCBInfo;

typedef TD_S32 (*OT_MAPI_VPROC_YuvDataProcCbFunc)(TD_HANDLE grpHdl, TD_HANDLE portHdl, OT_MAPI_FrameData *vportYuv,
    TD_VOID *privateData);

typedef struct {
    OT_MAPI_VPROC_YuvDataProcCbFunc procYuvCBFunc; /* dumo Yuv callback function */
    TD_VOID *privateData;                  /* Private data of the callback functions and parameters */
} OT_MAPI_VPROC_DumpYuvCBInfo;

typedef struct {
    OT_MAPI_VPROC_DumpYuvCBInfo dumpYuvDataCB;
    OT_MAPI_VPROC_DumpBnrRawCBInfo dumpBnrRawCB;
} OT_MAPI_VPROC_PhotoDumpCBInfo;

#ifdef SUPPORT_AVS
typedef struct {
    TD_HANDLE vpssHdl;
    TD_HANDLE vportHdl;
} OT_MAPI_VPROC_StitchSrcInfo;

typedef struct {
    OT_MAPI_VPROC_StitchMode mode;           /* Group work mode */
    TD_U32 pipeNum;           /* RW; Range: [1, 4]; Pipe number. */
    TD_BOOL isSyncPipe;           /* RW; Whether sync pipe image. */
    OT_MAPI_VPROC_StitchLut lutInfo;             /* Look up table. */
    OT_MAPI_VPROC_StitchGainAttr gainAttr;  /* Gain attribute. */
    OT_MAPI_VPROC_StitchOutputAttr outAttr; /* Output attribute. */
    OT_MAPI_FrameRateCtrl frameRateCtrl;
    OT_MAPI_VPROC_StitchSrcInfo stitchSrcInfo[OT_MAPI_VPROC_STITCH_PIPE_MAX_NUM];
} OT_MAPI_VPROC_StitchAttr;

typedef struct {
    TD_U32 width;
    TD_U32 height;
    OT_MAPI_CompressMode compressMode;
} OT_MAPI_VPROC_StitchPortAttr;

#endif

/** @} */ /** <!-- ==== VPROC End ==== */
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_VPROC_DEFINE_H__ */
