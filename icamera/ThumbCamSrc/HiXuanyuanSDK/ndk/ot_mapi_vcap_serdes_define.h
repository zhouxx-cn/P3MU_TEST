/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_vcap_serdes_define.h
 * @brief   serdes module
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_VCAP_SERDES_DEFINE_H__
#define __OT_MAPI_VCAP_SERDES_DEFINE_H__

#include "ot_mapi_comm_define.h"
#include "ot_mapi_vcap_arch_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     SERDES */
/** @{ */ /** <!-- [SERDES] */

#define OT_MAPI_VCAP_SERDES_MAX_NUM           4
#define OT_MAPI_VCAP_SERDES_BINDDEV_MAX_NUM   4

/* struct */
typedef struct {
    OT_MAPI_VCAP_WdrMode wdrMode;
    TD_U32 bindDevNum;
    TD_HANDLE bindDevHdl[OT_MAPI_VCAP_SERDES_BINDDEV_MAX_NUM];
} OT_MAPI_VCAP_SerdesDevInfo;

/** @} */ /** <!-- ==== SERDES End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_VCAP_SERDES_DEFINE_H__ */
