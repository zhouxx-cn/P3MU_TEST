/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2024. All rights reserved.
 * Description: Outer definition for media setting
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef SS_MEDIA_SETTING_H
#define SS_MEDIA_SETTING_H

#include "ot_media_videoin_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 SS_MEDIA_SetVencAttr(td_handle vencHdl, const OT_MEDIA_VencChnAttr *attr);

td_s32 SS_MEDIA_SetTimeOsdEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetStringOsdEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetLogoOsdEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetLdcEnable(td_u8 camIdx, td_bool enable);

#ifdef CONFIG_DIS_SUPPORT
td_s32 SS_MEDIA_SetDisEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetDisAlgAttr(td_u8 camIdx, const OT_MAPI_VCAP_DisAlgAttr *attr);


#endif

td_s32 SS_MEDIA_SetFlipEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetMirrorEnable(td_u8 camIdx, td_bool enable);

td_s32 SS_MEDIA_SetAoVolume(td_handle aoHdl, td_s32 volume);

td_s32 SS_MEDIA_MuteAo(td_handle aoHdl);

td_s32 SS_MEDIA_UnmuteAo(td_handle aoHdl);

td_s32 SS_MEDIA_ZoomVencWindow(td_handle vencHdl, td_bool cropEnable, OT_MAPI_Rect *cropRect);
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_MEDIA_SETTING_H */
