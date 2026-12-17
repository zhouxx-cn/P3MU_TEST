/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ss_mapi_osd.h
 * @brief   osd module
 * @date  2019-7-19
 */
#ifndef OT_MAPI_OSD_H
#define OT_MAPI_OSD_H

#include "ot_mapi_osd_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     OSD */
/** @{ */  /** <!-- [OSD] */

/** function interface */
/**
 * @brief init osd.
 * @return 0 init osd success.
 * @return Non 0 init osd failed.
 */
TD_S32 SS_MAPI_OSD_Init(TD_VOID);

/**
 * @brief deinit osd.
 * @return 0 deinit osd success.
 * @return Non 0 deinit osd failed.
 */
TD_S32 SS_MAPI_OSD_Deinit(TD_VOID);

/**
 * @brief set osd attr.
 * @param[in] osdIdx TD_U32: osd index.
 * @param[in] osdAttr OT_MAPI_OSD_Attr *: osd attr.
 * @return 0 set osd attr success.
 * @return Non 0 set osd attr failed.
 */
TD_S32 SS_MAPI_OSD_SetAttr(TD_U32 osdIdx, const OT_MAPI_OSD_Attr *osdAttr);

/**
 * @brief get osd attr.
 * @param[in] osdIdx TD_U32: osd index.
 * @param[out] osdAttr OT_MAPI_OSD_Attr *: osd attr.
 * @return 0 get osd attr success.
 * @return Non 0 get osd attr failed.
 */
TD_S32 SS_MAPI_OSD_GetAttr(TD_U32 osdIdx, OT_MAPI_OSD_Attr *osdAttr);

/**
 * @brief start osd.
 * @param[in] osdIdx TD_U32: osd index.
 * @return 0 start osd success.
 * @return Non 0 start osd failed.
 */
TD_S32 SS_MAPI_OSD_Start(TD_U32 osdIdx);

/**
 * @brief stop osd.
 * @param[in] osdIdx TD_U32: osd index.
 * @return 0 stop osd success.
 * @return Non 0 stop osd failed.
 */
TD_S32 SS_MAPI_OSD_Stop(TD_U32 osdIdx);

/**
 * @brief osd batch.
 * @param[in] batchId TD_U32: osd batch index.
 * @param[in] show TD_BOOL: show flag.
 * @return 0 osd batch success.
 * @return Non 0 osd batch failed.
 */
TD_S32 SS_MAPI_OSD_Batch(TD_U32 batchId, TD_BOOL show);

/** @} */  /** <!-- ==== OSD End ==== */
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */
#endif
