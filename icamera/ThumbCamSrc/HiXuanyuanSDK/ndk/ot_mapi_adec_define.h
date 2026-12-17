/**
* Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
*
* @file         ot_mapi_adec_define.h
* @brief       adec mapi struct declaration
* @date       2019/06/19
*/
#ifndef __OT_MAPI_ADEC_DEFINE_H__
#define __OT_MAPI_ADEC_DEFINE_H__

#include "ot_mapi_errno.h"
#include "ot_mapi_audio_adapt_define.h"
#include "ot_mapi_comm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     ADEC */
/** @{ */  /** <!-- [ADEC] */

/** error code
      invalid handle error for ADEC */
#define OT_MAPI_ADEC_EINVALIDHDL \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_INVALID_CHNID)
/* NULL point error for ADEC */
#define OT_MAPI_ADEC_ENULLPTR \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NULL_PTR)
/* media not inited */
#define OT_MAPI_ADEC_ENOTINITED \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_SYS_NOTREADY)
/* state error for ADEC */
#define OT_MAPI_ADEC_ESTATEERR \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_NOT_PERM)
/* at lease one parameter is illagal for ADEC */
#define OT_MAPI_ADEC_EILLPARAM \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_ILLEGAL_PARAM)
/* operation fail for ADEC */
#define OT_MAPI_ADEC_ERR_OPERATE_FAIL \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_OPERATE_FAIL)
/* buf full for ADEC */
#define OT_MAPI_ADEC_ERR_BUF_FULL \
    OT_MAPI_DEF_ERR(OT_MAPI_MOD_ADEC, MAPI_EN_ERR_LEVEL_ERROR, MAPI_EN_ERR_BUF_FULL)

typedef struct {
    OT_MAPI_AUDIO_Format          adecFormat;          /* Audio decoding Format */
    OT_MAPI_ADEC_Mode             adecMode;
} OT_MAPI_ADEC_Attr;


typedef struct {
    OT_MAPI_AUDIO_Frame *frame;
    OT_MAPI_AUDIO_Frame audioFrame;
    // Audio frame index, this index will be used as uniquely identify when release data.
    TD_U32 index;
} OT_MAPI_AUDIO_FrameInfo;


/** @} */  /** <!-- ==== ADEC End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_ADEC_DEFINE_H__ */
