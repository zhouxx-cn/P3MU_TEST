/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: head file of context
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef RECORDMNG_CONTEXT_H
#define RECORDMNG_CONTEXT_H

#if defined(CONFIG_RECORDMNG_MP4)
#include "ss_mp4_format.h"
#endif
#if defined(CONFIG_RECORDMNG_TS)
#include "ss_ts_format.h"
#endif
#include "ss_recordmng.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define RECMNG_FILE_MAX_STREAM_CNT  2
#define RECMNG_STREAM_MAX_TRACK_CNT 3

#define RECMNG_MP4_VIDEO_TIME_SCALE  120000
#define RECMNG_AUDIO_SLICE_COUNT     1
#define RECMNG_PRIV_DATA_SLICE_COUNT 1

#define RECMNG_FWRITE_RETRY_TIMES 200

typedef struct {
    TD_MW_PTR *recObj;
    td_bool isStart;
    td_bool isInsertFrame;
    td_u32 vencFrameCnt;
    td_u32 insertFrameCnt;
    td_u32 vencFrameRate;
    td_u32 playFps;
    OT_Track_Source_S trackSrc;
} RECMNG_TrackSrc;

typedef struct {
    TD_MW_PTR muxerObj;
    td_bool isAsyncFclose;
    OT_RECMNG_MuxerType muxerType;
    union {
#if defined(CONFIG_RECORDMNG_MP4)
        OT_MP4_CONFIG_S mp4Cfg;
#endif
#if defined(CONFIG_RECORDMNG_TS)
        OT_TS_CONFIG_S tsCfg;
#endif
    } muxerCfg;
    pthread_mutex_t muxerMutex;
} RECMNG_MuxerInfo;

typedef struct {
    td_char zoneName[OT_APPCOMM_COMM_STR_LEN];
    td_char bufName[OT_APPCOMM_COMM_STR_LEN];
    td_phys_addr_t bufPhyAddr;
} RECMNG_MmzBufInfo;

typedef struct {
    /* reserved */
} RECMNG_OsBufInfo;

typedef struct {
    OT_RECMNG_BufType bufType;
    union {
        RECMNG_MmzBufInfo mmzBufInfo;
        RECMNG_OsBufInfo osBufInfo;
    } bufInfo;
} RECMNG_BufAttr;

typedef struct {
    td_u32 trackCnt;
    RECMNG_TrackSrc recmngTrackSrc[RECMNG_STREAM_MAX_TRACK_CNT];
    RECMNG_BufAttr bufAttr;
} RECMNG_StreamInfo;

typedef struct {
    td_u32 streamCnt; /* stream count in specified file, should not beyond RECMNG_FILE_MAX_STREAM_CNT */
    RECMNG_StreamInfo streamInfo[RECMNG_FILE_MAX_STREAM_CNT];
    td_handle embeddedThmHdl;
    TD_MW_PTR thmTrackObj; /* thumbnail stream object, only available in ts muxer type */
    RECMNG_MuxerInfo muxerInfo;
} RECMNG_FileInfo;

typedef struct {
    td_bool isLoop;
    td_u32 queueSize;
    td_u32 fileIdx;
    OT_RECMNG_DelFileCb delFileCb;
    td_u32 queueIdx;
    td_char filename[OT_RECMNG_LOOP_MAX_QUEUE_SIZE][OT_APPCOMM_MAX_FILENAME_LEN];
} RECMNG_LoopMngInfo;

typedef enum {
    RECMNG_TASK_STATE_READY = 0,
    RECMNG_TASK_STATE_STARTING,
    RECMNG_TASK_STATE_STARTED,
    RECMNG_TASK_STATE_SPLITTING,
    RECMNG_TASK_STATE_STOPPING,
    RECMNG_TASK_STATE_BUTT
} RECMNG_TaskState;

typedef struct {
    td_bool isUsed;
    TD_MW_PTR recObj; /* record object, created by rec module, valid between create and destroy */

    td_u32 fileCnt;
    td_u32 streamCnt;
    RECMNG_FileInfo fileInfo[OT_RECMNG_TASK_MAX_FILE_CNT];

    OT_RECMNG_GetFilename getFilename;
    OT_RECMNG_Filename filename; /* record filename and thumbnail filename, update when getfilename is called */

    td_bool isAutoStop;

    OT_RECMNG_ThmType thmType;
    OT_RECMNG_IndependentThmAttr thmAttr;

    td_u32 recordingFileCnt; /* recording file count, increase when file begin, and decrease when file end */
    RECMNG_LoopMngInfo loopMngInfo;

    RECMNG_TaskState taskState;
    pthread_mutex_t stateMutex;
    pthread_cond_t recEventCond;
} RECMNG_TaskCtx;

td_s32 RECMNG_GetTrackSrc(OT_Track_Source_Handle trackSrc, TD_MW_PTR recObj, RECMNG_TrackSrc **recmngTrackSrc);

td_s32 RECMNG_GetTaskAndFileIdx(TD_MW_PTR muxerObj, td_u32 *taskIdx, td_u32 *fileIdx);

td_void RECMNG_SetTaskState(td_handle taskHdl, RECMNG_TaskState taskState);

td_void RECMNG_GetTaskCtx(td_handle taskHdl, RECMNG_TaskCtx **taskCtx);

td_s32 RECMNG_DestroyMuxer(TD_MW_PTR muxerObj, td_u32 taskIdx, td_u32 fileIdx);

td_s32 RECMNG_GetTaskHdl(TD_MW_PTR recObj, td_handle *taskHdl);

td_void RECMNG_InitTaskCtx(RECMNG_TaskCtx *taskCtx);

td_void RECMNG_DeinitTaskCtx(RECMNG_TaskCtx *taskCtx);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef RECORDMNG_CONTEXT_H */

