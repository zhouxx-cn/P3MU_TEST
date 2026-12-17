/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_ao_define.h
 * @brief   ao module
 * @date  2019-3-26
 */
#ifndef OT_MAPI_AO_DEFINE_H
#define OT_MAPI_AO_DEFINE_H

#include "ot_defines.h"
#include "ot_mapi_errno.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_audio_adapt_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/** \addtogroup     AO */
/** @{ */ /** <!-- [AO] */

/** error code
      invlalid Handle error for AO */
#define OT_MAPI_AO_EINVALIDHDL OT_MAPI_DEF_ERR(OT_MAPI_MOD_AO, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_DEVID)
/* NULL point error for AO */
#define OT_MAPI_AO_ENULLPTR    OT_MAPI_DEF_ERR(OT_MAPI_MOD_AO, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
/* media not inited */
#define OT_MAPI_AO_ENOTINITED  OT_MAPI_DEF_ERR(OT_MAPI_MOD_AO, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
/* state error for AO */
#define OT_MAPI_AO_ESTATEERR   OT_MAPI_DEF_ERR(OT_MAPI_MOD_AO, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
/* at lease one parameter is illagal for AO */
#define OT_MAPI_AO_EILLPARAM   OT_MAPI_DEF_ERR(OT_MAPI_MOD_AO, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)

#define MAPI_ADAPT_AO_SYSCHN_ID OT_AO_SYS_CHN_ID

/* Structure */
/** attr for ao pub */
typedef struct {
    OT_MAPI_AUDIO_SampleRate sampleRate;       /* Audio output samplerate, in Hz */
    OT_MAPI_AUDIO_BitWidth bitWidth;           /* Audio bit width */
    OT_MAPI_AUDIO_SoundMode soundMode;         /* momo or steror */
    OT_MAPI_AUDIO_TrackMode trackMode;         /* audio track mode */
    OT_MAPI_AIO_WorkMode workMode;             /* work mode for ao */
    TD_U32 ptNumPerFrm;                        /* sampling points every frame */
    OT_MAPI_AUDIO_SampleRate inSampleRate;     /* ao input resample for resample */
    OT_MAPI_AIO_I2sType i2sType;               /* i2s type */
} OT_MAPI_AO_Attr;

/** ao vqe config */
typedef struct {
    OT_MAPI_AUDIO_WorkState workState;
} OT_MAPI_AO_VqeAttr;

/** @} */ /** <!-- ==== AO ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* __OT_MAPI_AO_H__ */
