/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2019. All rights reserved.
 * Description: head file of muxer core
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_MUXER_CORE_H
#define RECORDMNG_MUXER_CORE_H

#include "recordmng_context.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

td_s32 RECMNG_GetMuxerConfig(const OT_RECMNG_MuxerCfg *muxerCfg, RECMNG_MuxerInfo *muxerInfo);

td_s32 RECMNG_GetMuxerOps(OT_RECMNG_MuxerType muxerType, td_bool isMainStream, OT_REC_MUXER_OPERATE_FN_S *muxerOps);

td_void RECMNG_InitMuxerCore(td_void);

td_void RECMNG_DeinitMuxerCore(td_void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_MUXER_CORE_H */

