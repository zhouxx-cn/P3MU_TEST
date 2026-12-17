/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_acap_define.h
 * @brief   acap module
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_ACAP_DEFINE_H__
#define __OT_MAPI_ACAP_DEFINE_H__

#include "ot_mapi_audio_adapt_define.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_errno.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     ACAP */
/** @{ */ /** <!-- [ACAP] */

/* Error code
    Invalid handle error for acap */
#define OT_MAPI_ACAP_EINVALIDHDL OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_DEVID)
/** Null pointer error for acap */
#define OT_MAPI_ACAP_ENULLPTR    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
/** media sys not inited error for acap */
#define OT_MAPI_ACAP_ENOINITED   OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
/** current state error for acap */
#define OT_MAPI_ACAP_ESTATEERR   OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
/** illegal parameter error for acap */
#define OT_MAPI_ACAP_EILLPARAM   OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
/** invalid fd error for acap */
#define OT_MAPI_ACAP_EINVALIDFD  OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_UNEXIST)
/** operate failed  for acap */
#define OT_MAPI_ACAP_EOPERATE    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ACAP, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_OPERATE_FAIL)

/* Structure */
/** Acap init attr */
typedef struct {
    OT_MAPI_AUDIO_SampleRate sampleRate;    /* Audio sampling rate, in Hz */
    OT_MAPI_AUDIO_BitWidth   bitWidth;      /* Audio bit width */
    OT_MAPI_AUDIO_SoundMode  soundMode;     /* momo or steror */
    OT_MAPI_AUDIO_TrackMode  trackMode;     /* audio track mode */
    OT_MAPI_AIO_WorkMode     workMode;      /* Audio workmode , eg I2S master or slave */
    TD_U32                   ptNumPerFrm;   /* sampling points every frame */
    OT_MAPI_AIO_AcodecMixer  mixerMicMode;  /* mixer mic input mode for acodec */
    OT_MAPI_AUDIO_SampleRate resampleRate;  /* for resampler frame */
    OT_MAPI_AIO_I2sType      i2sType;       /* i2s type */
} OT_MAPI_ACAP_Attr;

/** @} */ /** <!-- ==== ACAP End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_ACAP_H_ */
