/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: Outer definition for media audio
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef SS_MEDIA_AUDIO_H
#define SS_MEDIA_AUDIO_H

#include "ot_media_audio_define.h"
#include "ot_media_videoin_define.h"
#include "ot_media_sys_comm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 SS_MEDIA_InitAudioIn(const OT_MEDIA_AudioInCfg *cfg);

td_s32 SS_MEDIA_DeinitAudioIn(td_void);

td_s32 SS_MEDIA_GetAudioInCfg(OT_MEDIA_AudioInCfg *cfg);

td_s32 SS_MEDIA_StartAudioOut(const OT_MEDIA_AudioOutCfg *cfg);

td_s32 SS_MEDIA_StopAudioOut(td_void);

td_s32 SS_MEDIA_GetAudioOutCfg(OT_MEDIA_AudioOutCfg *cfg);

td_s32 SS_MEDIA_InitAdec(const OT_MEDIA_AdecCfg *cfg);

td_s32 SS_MEDIA_DeinitAdec(td_void);

td_s32 SS_MEDIA_InitAenc(const OT_MEDIA_AencAttr *mediaAencAttr);

td_s32 SS_MEDIA_StartAenc(td_handle aencHdl);

td_s32 SS_MEDIA_StopAenc(td_handle aencHdl);

td_s32 SS_MEDIA_GetAudioInfo(td_handle aencHdl, OT_MEDIA_AudioInfo *audioInfo);

td_s32 SS_MEDIA_SendAudioOutFrame(td_bool sysFrame, td_handle audioOutHdl, td_u32 audioOutChn,
    const OT_MAPI_AUDIO_Frame *audioFrame);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_MEDIA_AUDIO_H */
