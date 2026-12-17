/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2019. All rights reserved.
 */
#ifndef __TIMER_ERR_H__
#define __TIMER_ERR_H__

#include "ot_error_def.h"  /* error code generation rules */
#include "ot_defs.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/* From 0x40 to 0xFF */
typedef enum {
    APP_TIMER_ERR_CANCEL = 0xd4,  /* cancel timer error */
    APP_TIMER_ERR_CLEANUP = 0xd5, /* clean up timer error */
    APP_TIMER_ERR_RESET = 0xd6,   /* reset timer error */
    APP_TIMER_ERR_BUTT = 0xFF
} APP_TIMER_ERR_CODE_E;

#define OT_ERR_TIMER_NULL_PTR OT_APP_DEF_ERR(OT_APPID_TIMER, APP_ERR_LEVEL_ERROR, APP_ERR_NULL_PTR)
#define OT_ERR_TIMER_CANCEL   OT_APP_DEF_ERR(OT_APPID_TIMER, APP_ERR_LEVEL_ERROR, APP_TIMER_ERR_CANCEL)
#define OT_ERR_TIMER_CLEANUP  OT_APP_DEF_ERR(OT_APPID_TIMER, APP_ERR_LEVEL_ERROR, APP_TIMER_ERR_CLEANUP)
#define OT_ERR_TIMER_RESET    OT_APP_DEF_ERR(OT_APPID_TIMER, APP_ERR_LEVEL_ERROR, APP_TIMER_ERR_RESET)

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* __TIMER_ERR_H__ */
