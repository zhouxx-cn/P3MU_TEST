/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: Outer definition for media videoout
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef OT_MEDIA_VIDEOOUT_DEFINE_H
#define OT_MEDIA_VIDEOOUT_DEFINE_H

#include "ot_media_comm_define.h"
#include "ot_mapi_disp_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

typedef struct {
    td_bool enable; /* video display window crop enable or not */
    td_u32 maxH;    /* fixed */
    td_u32 curH;    /* range: [0, maxH-1] */
    OT_MEDIA_VideoMod cropMod;
} OT_MEDIA_CropCfg;

typedef struct {
    td_bool enable;
    td_handle wndHdl;
    OT_MEDIA_VideoModCfg bindSrc;
    OT_MAPI_Rotation rotate;
    OT_MAPI_AspectRatioAttr aspectRatio;
    OT_MAPI_DISP_WindowAttr wndAttr;
    OT_MEDIA_CropCfg cropCfg;
} OT_MEDIA_DispWndAttr;

typedef struct {
    td_bool enable;
    OT_MAPI_DISP_CscAttrEx cscAttrEx;
} OT_MEDIA_DispCscAttr;

typedef struct {
    td_bool enable;
    td_handle dispHdl;
    OT_MAPI_DISP_Attr dispAttr;
    OT_MAPI_Size imageSize;
    td_u32 bufferLen;
    OT_MEDIA_DispCscAttr cscAttr;
    OT_MEDIA_DispWndAttr wndAttr[OT_MEDIA_DISP_WND_MAX_CNT];
} OT_MEDIA_DispCfg;

typedef struct {
    OT_MEDIA_DispCfg dispCfg[OT_MEDIA_DISP_MAX_CNT];
} OT_MEDIA_VideoOutCfg;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MEDIA_VIDEOOUT_DEFINE_H */
