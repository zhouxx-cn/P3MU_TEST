/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2024. All rights reserved.
 * Description: Outer definition for media videoIn
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef SS_MEDIA_VIDEOIN_H
#define SS_MEDIA_VIDEOIN_H

#include "ot_media_videoin_define.h"
#include "ot_media_sys_comm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 SS_MEDIA_InitVideoIn(const OT_MEDIA_VideoInCfg *cfg);

td_s32 SS_MEDIA_DeinitVideoIn(td_void);

td_s32 SS_MEDIA_ResetVideoIn(const OT_MEDIA_VideoInCfg *videoInCfg);

td_s32 SS_MEDIA_InitVenc(const OT_MEDIA_VencAttr *mediaVencAttr);

td_s32 SS_MEDIA_StartVenc(td_handle vencHdl, td_s32 frameCnt);

td_s32 SS_MEDIA_StopVenc(td_handle vencHdl);

td_s32 SS_MEDIA_InitOsd(const OT_MAPI_SYS_FontAttr *fontAttr);

td_s32 SS_MEDIA_DeinitOsd(td_void);

td_s32 SS_MEDIA_StartOsd(const OT_MEDIA_OsdCfg *osdCfg);

td_s32 SS_MEDIA_StopOsd(td_void);

td_bool SS_MEDIA_IsVencStarted(td_handle vencHdl);

td_s32 SS_MEDIA_RebindVenc(td_handle vencHdl, const OT_MEDIA_VencBindSrc *dstBindsrc);

td_s32 SS_MEDIA_GetVideoInfo(td_handle vencHdl, OT_MEDIA_VideoInfo *videoInfo);

td_s32 SS_MEDIA_RegisterOsdBitmapInfo(const OT_MEDIA_OsdBitmapInfo *info);

#ifdef CONFIG_QUICK_CHANGEMODE
td_s32 SS_MEDIA_SetViDevTimeFrameRate(const td_handle vcapDevHdl, const td_u32 frameRate);
#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_MEDIA_VIDEOIN_H */
