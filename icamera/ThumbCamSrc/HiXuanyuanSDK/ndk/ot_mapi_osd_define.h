/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_osd_define.h
 * @brief   osd module
 * @date  2019-7-19
 */
#ifndef OT_OSD_DEFINE_H
#define OT_OSD_DEFINE_H

#include "ot_mapi_osd_adapt_define.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_errno.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */


/* error code for osd */
#define OT_MAPI_OSD_EHANDLE_ILLEGAL \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_CHNID)
#define OT_MAPI_OSD_EILLEGAL_PARAM \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
#define OT_MAPI_OSD_ENULL_PTR   OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
#define OT_MAPI_OSD_ENOT_PERM   OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
#define OT_MAPI_OSD_ENOMEM      OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOMEM)
#define OT_MAPI_OSD_ENOT_INITED OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
#define OT_MAPI_OSD_ENOFONT OT_MAPI_DEF_ERR(OT_MAPI_MOD_OSD, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NO_FONT)

/** struct define */
/** OSD Type Enum */
typedef enum {
    OT_MAPI_OSD_TYPE_TIME = 0,
    OT_MAPI_OSD_TYPE_STRING,
    OT_MAPI_OSD_TYPE_BITMAP,
    OT_MAPI_OSD_TYPE_CIRCLE,
    OT_MAPI_OSD_TYPE_BUTT
} OT_MAPI_OSD_Type;

/** OSD Time Format Enum */
typedef enum {
    OT_MAPI_OSD_TIMEFMT_YMD24H = 0, /* eg. 2017-03-10 23:00:59 */
    OT_MAPI_OSD_TIMEFMT_BUTT
} OT_MAPI_OSD_TimeFmt;

/** OSD Binded Module enum */
typedef enum {
    OT_MAPI_OSD_BINDMOD_VCAP = 0,
    OT_MAPI_OSD_BINDMOD_VPROC,
    OT_MAPI_OSD_BINDMOD_STITCH,
    OT_MAPI_OSD_BINDMOD_VENC,
    OT_MAPI_OSD_BINDMOD_DISP,
    OT_MAPI_OSD_BINDMOD_BUTT
} OT_MAPI_OSD_BindMod;

typedef enum {
    OT_MAPI_OSD_COORDINATE_RATIO_COOR = 0,   /* Ratio coordinate. */
    OT_MAPI_OSD_COORDINATE_ABS_COOR          /* Absolute coordinate. */
} OT_MAPI_OSD_CoordinateMod;

/** OSD Display Attribute */
typedef struct {
    TD_BOOL show;
    OT_MAPI_OSD_BindMod bindedMod; /* OSD Binded Module: Static  */
    TD_HANDLE modHdl; /* Binded Module  Handle: Static eg.VcapPipeHdl VpssHdl  StitchHdl     DispHdl */
    TD_HANDLE chnHdl; /* Binded Channel Handle: Static eg.PipeChnHdl  VPortHdl StitchPortHdl WndHdl  VencHdl */
    TD_U32  fgAlpha;
    TD_U32  bgAlpha;
    OT_MAPI_OSD_CoordinateMod coordinateMod;   /* Coordinate mode of the osd start Position. */
    OT_MAPI_Point startPos; /* OSD Start Position */
    OT_MAPI_OSD_AttachDest attachDest; /* only for venc */
    TD_U32 batchId;
} OT_MAPI_OSD_DispAttr;

/** osd pixel format enum */
typedef enum {
    OT_MAPI_OSD_PIXEL_FMT_RGB1555 = 0,
    OT_MAPI_OSD_PIXEL_FMT_BUTT
} OT_MAPI_OSD_PixelFmt;

typedef struct {
    OT_MAPI_OSD_TimeFmt timeFmt;
    OT_MAPI_Size  fontSize;
    TD_U32  bgColor;
} OT_MAPI_OSD_TimeContent;

typedef struct {
    TD_U32             width;
    TD_U32             height;
} OT_MAPI_OSD_CircleContent;

typedef struct {
    OT_MAPI_OSD_Type type;
    TD_U32  color;
    union {
        OT_MAPI_OSD_TimeContent timeContent;
        OT_MAPI_StrContent strContent;
        OT_MAPI_OSD_CircleContent circleContent;
        OT_MAPI_OSD_Bitmap bitmapContent;
    };
} OT_MAPI_OSD_Content;

/* OSD Parameter */
typedef struct  {
    TD_U32 dispNum; /* Binded Display Number for this OSD */
    OT_MAPI_OSD_DispAttr dispAttr[OT_MAPI_OSD_MAX_DISP_CNT];
    OT_MAPI_OSD_Content osdContent;
} OT_MAPI_OSD_Attr;


#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_OSD_DEFINE_H */
