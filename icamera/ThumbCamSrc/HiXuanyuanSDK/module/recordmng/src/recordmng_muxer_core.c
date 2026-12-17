/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2019. All rights reserved.
 * Description: source file of muxer core
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#include "recordmng_muxer_core.h"
#include <pthread.h>
#include <unistd.h>
#include <errno.h>
#include "ss_eventhub.h"
#include "ss_appcomm_util.h"
#include "recordmng_muxer_async.h"
#if defined(CONFIG_RECORDMNG_MP4)
#include "recordmng_muxer_mp4.h"
#endif
#if defined(CONFIG_RECORDMNG_TS)
#include "recordmng_muxer_ts.h"
#endif


td_s32 RECMNG_GetMuxerConfig(const OT_RECMNG_MuxerCfg *muxerCfg, RECMNG_MuxerInfo *muxerInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerCfg, TD_FAILURE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerInfo, TD_FAILURE);

    MLOGD("muxer type[%d] [0:MP4,1:MOV,2:TS]\n", muxerCfg->muxerType);
    switch (muxerCfg->muxerType) {
#if defined(CONFIG_RECORDMNG_MP4)
        case OT_RECMNG_MUXER_MP4: /* fall-through */
        case OT_RECMNG_MUXER_MOV:
            muxerInfo->muxerCfg.mp4Cfg.enConfigType = OT_MP4_CONFIG_MUXER;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32VBufSize = muxerCfg->vbufSize;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32PreAllocUnit = muxerCfg->preAllocUnit;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.bCo64Flag = TD_FALSE;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.bConstantFps = muxerCfg->isConstantFps;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32BackupUnit = muxerCfg->muxerCfg.mp4Cfg.repairUnit;
            muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.enFormatProfile = OT_MP4_FORMAT_MP42;

            MLOGD("VBufsize[%uBytes], PreAllocUnit[%uBytes], BackupUnit[%uBytes]\n",
                muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32VBufSize,
                muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32PreAllocUnit,
                muxerInfo->muxerCfg.mp4Cfg.stMuxerConfig.u32BackupUnit);
            break;
#endif
#if defined(CONFIG_RECORDMNG_TS)
        case OT_RECMNG_MUXER_TS:
            muxerInfo->muxerCfg.tsCfg.enConfigType = OT_TS_CONFIG_MUXER;
            muxerInfo->muxerCfg.tsCfg.stMuxerConfig.u32VBufSize = muxerCfg->vbufSize;
            muxerInfo->muxerCfg.tsCfg.stMuxerConfig.u32PreAllocUnit = muxerCfg->preAllocUnit;

            MLOGD("VBufsize[%uBytes], PreAllocUnit[%uBytes]\n", muxerInfo->muxerCfg.tsCfg.stMuxerConfig.u32VBufSize,
                muxerInfo->muxerCfg.tsCfg.stMuxerConfig.u32PreAllocUnit);
            break;
#endif
        default:
            MLOGE("Invalid muxer type[%u]\n", muxerCfg->muxerType);
            return TD_FAILURE;
    }

    muxerInfo->muxerType = muxerCfg->muxerType;
    return TD_SUCCESS;
}

td_s32 RECMNG_GetMuxerOps(OT_RECMNG_MuxerType muxerType, td_bool isMainStream, OT_REC_MUXER_OPERATE_FN_S *muxerOps)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(muxerOps, TD_FAILURE);

    switch (muxerType) {
#if defined(CONFIG_RECORDMNG_MP4)
        case OT_RECMNG_MUXER_MP4: /* fall-through */
        case OT_RECMNG_MUXER_MOV:
            muxerOps->pfnCreateMuxer = isMainStream ? RECMNG_CreateMp4Muxer : RECMNG_CreateMp4SlaveMuxer;
            muxerOps->pfnDestroyMuxer = isMainStream ? RECMNG_DestroyMp4Muxer : RECMNG_DestroyMp4SlaveMuxer;
            muxerOps->pfnCreateTrack = RECMNG_CreateMp4MuxerTrack;
            muxerOps->pfnWriteFrame = RECMNG_WriteMp4MuxerFrame;
            break;
#endif
#if defined(CONFIG_RECORDMNG_TS)
        case OT_RECMNG_MUXER_TS:
            muxerOps->pfnCreateMuxer = isMainStream ? RECMNG_CreateTsMuxer : RECMNG_CreateTsSlaveMuxer;
            muxerOps->pfnDestroyMuxer = isMainStream ? RECMNG_DestroyTsMuxer : RECMNG_DestroyTsSlaveMuxer;
            muxerOps->pfnCreateTrack = RECMNG_CreateTsMuxerTrack;
            muxerOps->pfnWriteFrame = RECMNG_WriteTsMuxerFrame;
            break;
#endif
        default:
            MLOGE("Invalid muxer type[%u]\n", muxerType);
            return TD_FAILURE;
    }

    return TD_SUCCESS;
}

td_void RECMNG_InitMuxerCore(td_void)
{
#ifdef RECMNG_SUPPORT_ASYNC_STOP
    RECMNG_InitAsyncDestroyMuxer();
#endif
}

td_void RECMNG_DeinitMuxerCore(td_void)
{
#ifdef RECMNG_SUPPORT_ASYNC_STOP
    RECMNG_DeinitAsyncDestroyMuxer();
#endif
}

