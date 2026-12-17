/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2021-2022. All rights reserved.
 *
 * @file   ot_mapi_venc_arch_define.h
 * @brief   comm mapi adapt mpi struct declaration
 * @date  2021-12-23
 */
#ifndef OT_MAPI_VENC_ARCH_DEFINE_H
#define OT_MAPI_VENC_ARCH_DEFINE_H

#include "ot_mw_type.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* the nalu type of H265E */
typedef enum {
    OT_MAPI_VENC_H265E_NALU_BSLICE = 0,                          /* B SLICE types */
    OT_MAPI_VENC_H265E_NALU_PSLICE = 1,                          /* P SLICE types */
    OT_MAPI_VENC_H265E_NALU_ISLICE = 2,                          /* I SLICE types */
    OT_MAPI_VENC_H265E_NALU_IDRSLICE = 19,                       /* IDR SLICE types */
    OT_MAPI_VENC_H265E_NALU_VPS    = 32,                         /* VPS types */
    OT_MAPI_VENC_H265E_NALU_SPS    = 33,                         /* SPS types */
    OT_MAPI_VENC_H265E_NALU_PPS    = 34,                         /* PPS types */
    OT_MAPI_VENC_H265E_NALU_SEI    = 39,                         /* SEI types */
    OT_MAPI_VENC_H265E_NALU_ENHANCE  = 64,

    OT_MAPI_VENC_H265E_NALU_BUTT
} OT_MAPI_VENC_H265ENaluType;

typedef enum {
    OT_MAPI_VENC_SVAC3_NALU_BUTT
} OT_MAPI_VENC_SVAC3ENaluType;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MAPI_VENC_ARCH_DEFINE_H */
