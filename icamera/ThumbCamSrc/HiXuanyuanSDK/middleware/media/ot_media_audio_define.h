/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2022. All rights reserved.
 * Description: Outer definition for media audio
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef OT_MEDIA_AUDIO_DEFINE_H
#define OT_MEDIA_AUDIO_DEFINE_H

#include "ot_media_comm_define.h"
#include "ot_mapi_acap_define.h"
#include "ot_mapi_aenc_define.h"
#include "ot_mapi_aenc_adpt.h"
#include "ot_mapi_ao_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

typedef struct {
    td_u32 sampleRate;                 /* sampling rate of audio: 8000, 16000, 48000 */
    td_u32 avgBytesPerSec;             /* eg, 16000, 24000, 32000, 40000, 48000 */
    td_u32 pointNumPerFrame;           /* sampling point number per frame */
    td_u16 sampleBitWidth;             /* eg, sample bit width:  8, 16, 32 */
    OT_MAPI_AUDIO_Format aencFormat;   /* audio encoding type */
    OT_MAPI_AUDIO_SoundMode soundMode; /* sound mode, such as single channel, stereo */
} OT_MEDIA_AudioInfo;

typedef struct {
    td_bool enable;
    td_handle chnHdl;
    td_bool enableVqe;
} OT_MEDIA_AcapChnAttr;

typedef struct {
    td_bool enable;
    td_handle acapHdl;
    OT_MAPI_ACAP_Attr acapAttr;
    td_s32 audioGain; /* percent volume */
    OT_MEDIA_AcapChnAttr chnAttr[OT_MEDIA_ACAP_CHN_MAX_CNT];
} OT_MEDIA_AcapAttr;

typedef struct {
    td_bool enable;
    td_handle aencHdl;
    td_handle acapHdl;    /* binded audio capture handle */
    td_handle acapChnHdl; /* binded audio capture channel handle */
    OT_MAPI_AUDIO_Format format;
    td_u32 pointNumPerFrame; /* sampling point number per frame */
    union {
        OT_MAPI_AENC_AacAttr aacAttr;
        OT_MAPI_AENC_Mp3Attr mp3Attr;
    } encoderAttr;
} OT_MEDIA_AencAttr;

typedef struct {
    OT_MEDIA_AcapAttr acapAttr[OT_MEDIA_ACAP_MAX_CNT];
} OT_MEDIA_AcapCfg;

typedef struct {
    OT_MEDIA_AencAttr aencAttr[OT_MEDIA_AENC_MAX_CNT];
} OT_MEDIA_AencCfg;

typedef struct {
    OT_MEDIA_AcapCfg acapCfg;
    OT_MEDIA_AencCfg aencCfg;
} OT_MEDIA_AudioInCfg;

typedef struct {
    td_bool enable;
    td_handle chnHdl;
} OT_MEDIA_AoChnAttr;

typedef struct {
    td_bool enable;
    td_handle aoHdl;
    OT_MAPI_AO_Attr aoAttr;
    td_s32 volume;
    OT_MEDIA_AoChnAttr chnAttr[OT_MEDIA_AO_CHN_MAX_CNT];
} OT_MEDIA_AoAttr;

typedef struct {
    OT_MEDIA_AoAttr aoAttr[OT_MEDIA_AO_MAX_CNT];
} OT_MEDIA_AoCfg;

typedef struct {
    OT_MEDIA_AoCfg aoCfg;
} OT_MEDIA_AudioOutCfg;

typedef struct {
    td_u32 bindCnt;
    td_handle modHdl[OT_MEDIA_ADEC_BIND_DST_CNT];
    td_handle chnHdl[OT_MEDIA_ADEC_BIND_DST_CNT];
} OT_MEDIA_AdecBindDst;


typedef struct {
    td_bool enable;
    td_handle adecHdl;
    OT_MEDIA_AdecBindDst bindDst;
    OT_MAPI_ADEC_Attr aacAttr;
} OT_MEDIA_AdecAttr;

typedef struct {
    OT_MEDIA_AdecAttr adecAttr[OT_MEDIA_ADEC_MAX_CNT];
} OT_MEDIA_AdecCfg;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MEDIA_AUDIO_DEFINE_H */
