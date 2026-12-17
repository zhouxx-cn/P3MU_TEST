/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: Outer definition for media videoOut
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef SS_MEDIA_VIDEOOUT_H
#define SS_MEDIA_VIDEOOUT_H

#include "ot_media_videoout_define.h"
#include "ot_media_videoin_define.h"
#include "ot_media_audio_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 SS_MEDIA_RegisterEvent(td_void);

td_s32 SS_MEDIA_InitVideoOut(const OT_MEDIA_VideoOutCfg *cfg);

td_s32 SS_MEDIA_DeinitVideoOut(td_void);

td_s32 SS_MEDIA_StartVideoOut(const OT_MEDIA_VideoOutCfg *cfg);

td_s32 SS_MEDIA_StopVideoOut(td_void);

td_s32 SS_MEDIA_SetDisplayGraphicCSC(td_handle dispHdl);

td_s32 SS_MEDIA_GetVideoLayerBufferLen(const OT_MEDIA_DispCfg *cfg, const OT_MAPI_Size *frameSize, td_u32 *buffLen);

td_s32 SS_MEDIA_CropDispWindow(td_handle wndHdl, const OT_MEDIA_CropCfg *cropCfg);

td_s32 SS_MEDIA_UpdateLcdDispCfg(OT_MEDIA_VideoInCfg *videoInCfg, OT_MEDIA_VideoOutCfg *videoOutCfg);

td_s32 SS_MEDIA_GetVideoOutCfg(OT_MEDIA_VideoOutCfg *cfg);


#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_MEDIA_VIDEOOUT_H */
