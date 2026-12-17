/**
* Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
*
* @file         ot_mapi_osd_adapt_define.h
* @brief       osd mapi adapt mpi struct declaration
* @date       2019/09/06
*/
#ifndef __OT_MAPI_OSD_ADAPT_DEFINE_H__
#define __OT_MAPI_OSD_ADAPT_DEFINE_H__

#include "ot_mapi_comm_adapt_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */


typedef enum {
    OT_MAPI_ATTACH_JPEG_MAIN = 0,
    OT_MAPI_ATTACH_JPEG_MPF0,
    OT_MAPI_ATTACH_JPEG_MPF1,
    OT_MAPI_ATTACH_JPEG_BUTT
} OT_MAPI_OSD_AttachDest;

typedef struct {
    OT_MAPI_PixelFormat pixelFormat;      /* Bitmap's pixel format */
    TD_U32 width;                         /* Bitmap's width */
    TD_U32 height;                        /* Bitmap's height */
    TD_VOID* MAPI_ALIGN_ATTRIBUTE data;   /* Address of Bitmap's data */
} OT_MAPI_OSD_Bitmap;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_OSD_ADAPT_DEFINE_H__ */
