/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2021. All rights reserved.
 * Description: head file of record manager
 * Author: Software Develop Team
 * Create: 2017-12-13
 */

#ifndef SS_RECORDMNG_H
#define SS_RECORDMNG_H

#include "ss_recorder_pro.h"
#include "ot_appcomm_ref_define.h"
#include "ot_media_comm_define.h"
#include "ot_media_videoin_define.h"
#include "ot_media_audio_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_RECMNG_MAX_TASK_CNT 6

#define OT_RECMNG_TASK_MIN_FILE_CNT 1
#define OT_RECMNG_TASK_MAX_FILE_CNT 4

#define OT_RECMNG_FILE_MIN_VIDEO_TRACK_CNT     1
#define OT_RECMNG_FILE_MAX_VIDEO_TRACK_CNT     2
#define OT_RECMNG_FILE_MAX_AUDIO_TRACK_CNT     1
#define OT_RECMNG_FILE_MAX_PRIV_DATA_TRACK_CNT 1

#define OT_RECMNG_LOOP_MIN_QUEUE_SIZE 1
#define OT_RECMNG_LOOP_MAX_QUEUE_SIZE 10

#define OT_RECMNG_MAX_PRIV_DATA_LEN 128

#define OT_RECMNG_MUXER_CNT_TO_ALL_TASKS_IS_ZERO (-1)

/* define error code */
#define OT_RECMNG_EINVAL            OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_EINVAL) /* illegal parameter */
#define OT_RECMNG_ENOINIT           OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_ENOINIT)
#define OT_RECMNG_EINITIALIZED      OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_EINITIALIZED) /* already initialized */
#define OT_RECMNG_ETASK_NOT_CREATED OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_ERRNO_CUSTOM_BASE + 1)
#define OT_RECMNG_ETASK_NOT_STARTED OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_ERRNO_CUSTOM_BASE + 2)
#define OT_RECMNG_ESPLITTING        OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_ERRNO_CUSTOM_BASE + 3)
#define OT_RECMNG_EBUSY             OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_EBUSY)
#define OT_RECMNG_EMAXTASK          OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_EFULL)
#define OT_RECMNG_ETIMEOUT          OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_ERRNO_CUSTOM_BASE + 4)
#define OT_RECMNG_EINTER            OT_REF_ERR_ID(OT_REF_MOD_RECMNG, OT_EINTER) /* Internal error */

typedef struct {
    td_u64 timeStamp;
    td_u8 *dataBuffer;
    td_u32 dataLength;
} OT_RECMNG_PrivData;

typedef struct {
    td_u32 frameRate;
    td_u32 byteRate;
    td_bool isStrictSync;
} OT_RECMNG_PrivDataInfo;

/* define event ID */
typedef enum {
    OT_EVENT_RECMNG_FILE_BEGIN = OT_REF_EVENT_ID(OT_REF_MOD_RECMNG, 0),
    OT_EVENT_RECMNG_FILE_END,
    OT_EVENT_RECMNG_MANUAL_SPLIT_FILE_END,
    OT_EVENT_RECMNG_ERROR,            /* create/write/close file fail, read data error, internal operation fail */
    OT_EVENT_RECMNG_MUXER_CNT_CHANGE, /* arg1(>0: taskHdl; -1: all task's muxerCnt is 0), arg2:task's muxerCnt */
    OT_EVENT_RECMNG_TASK_START,
    OT_EVENT_RECMNG_TASK_STOP,
    OT_EVENT_RECMNG_TASK_AUTO_STOP,
    OT_EVENT_RECMNG_BUTT
} OT_RECMNG_Event;

/* record callback: video */
typedef td_s32 (*OT_RECMNG_GetVideoInfoCb)(td_handle vencHdl, OT_MEDIA_VideoInfo *videoInfo);
typedef td_s32 (*OT_RECMNG_StartVencCb)(td_handle vencHdl, td_s32 frameCnt);
typedef td_s32 (*OT_RECMNG_StopVencCb)(td_handle vencHdl);

/* record callback: audio */
typedef td_s32 (*OT_RECMNG_GetAudioInfoCb)(td_handle aencHdl, OT_MEDIA_AudioInfo *audioInfo);
typedef td_s32 (*OT_RECMNG_StartAencCb)(td_handle aencHdl);
typedef td_s32 (*OT_RECMNG_StopAencCb)(td_handle aencHdl);

/* record callback: private data */
typedef td_s32 (*OT_RECMNG_GetPrivDataInfoCb)(td_handle privDataHdl, OT_RECMNG_PrivDataInfo *privDataInfo);
typedef td_s32 (*OT_RECMNG_StartPrivDataCb)(td_handle privDataHdl, td_void *invokeData);
typedef td_s32 (*OT_RECMNG_StopPrivDataCb)(td_handle privDataHdl, td_void *invokeData);

typedef struct {
    OT_RECMNG_GetVideoInfoCb getVideoInfoCb;
    OT_RECMNG_StartVencCb startVencCb;
    OT_RECMNG_StopVencCb stopVencCb;

    OT_RECMNG_GetAudioInfoCb getAudioInfoCb;
    OT_RECMNG_StartAencCb startAencCb;
    OT_RECMNG_StopAencCb stopAencCb;

    OT_RECMNG_GetPrivDataInfoCb getPrivDataInfoCb;
    OT_RECMNG_StartPrivDataCb startPrivDataCb;
    OT_RECMNG_StopPrivDataCb stopPrivDataCb;
} OT_RECMNG_MediaOps;

typedef enum {
    OT_RECMNG_BUF_TYPE_MMZ = 0,
    OT_RECMNG_BUF_TYPE_OS,
    OT_RECMNG_BUF_TYPE_BUTT
} OT_RECMNG_BufType;

typedef struct {
    td_char zoneName[OT_APPCOMM_COMM_STR_LEN];
    td_char bufName[OT_APPCOMM_COMM_STR_LEN];
} OT_RECMNG_MmzBufCfg;

typedef struct {
    /* reserved */
} OT_RECMNG_OsBufCfg;

typedef struct {
    OT_RECMNG_BufType bufType;
    union {
        OT_RECMNG_MmzBufCfg mmzBufCfg;
        OT_RECMNG_OsBufCfg osBufCfg;
    } bufCfg;
} OT_RECMNG_BufCfg;

typedef struct {
    td_u32 vencCnt;
    td_u32 aencCnt;
    td_u32 privDataCnt;
    td_handle vencHdl[OT_RECMNG_FILE_MAX_VIDEO_TRACK_CNT];         /* OT_INVALID_HANDLE: not support */
    td_u32 bufferTimeMsec[OT_RECMNG_FILE_MAX_VIDEO_TRACK_CNT];     /* record buffer size in mili second */
    td_handle aencHdl[OT_RECMNG_FILE_MAX_AUDIO_TRACK_CNT];         /* OT_INVALID_HANDLE: not support */
    td_handle privDataHdl[OT_RECMNG_FILE_MAX_PRIV_DATA_TRACK_CNT]; /* OT_INVALID_HANDLE: not support */
    td_handle embeddedThmHdl;                                      /* OT_INVALID_HANDLE: not support */
} OT_RECMNG_FileDataSrc;

typedef enum {
    OT_RECMNG_MUXER_MP4 = 0,
    OT_RECMNG_MUXER_MOV,
    OT_RECMNG_MUXER_TS,
    OT_RECMNG_MUXER_BUTT
} OT_RECMNG_MuxerType;

typedef struct {
    td_u32 repairUnit; /* unit: bytes, range: [10M,500M], 0: not support repair */
} OT_RECMNG_Mp4MuxerCfg;

typedef struct {
    td_u32 repairUnit; /* unit: bytes, range: [10M,500M], 0: not support repair */
} OT_RECMNG_MovMuxerCfg;

typedef struct {
    /* reserved */
} OT_RECMNG_TsMuxerCfg;

typedef struct {
    OT_RECMNG_MuxerType muxerType;
    union {
        OT_RECMNG_Mp4MuxerCfg mp4Cfg;
        OT_RECMNG_MovMuxerCfg movCfg;
        OT_RECMNG_TsMuxerCfg tsCfg;
    } muxerCfg;
    td_u32 preAllocUnit;   /* unit: Byte, range: [0,100M], 0 for not use pre allocate function, suggest 20M */
    td_u32 vbufSize;       /* unit: Byte, range: (0,5M], the vbuf size for fwrite */
    td_bool isConstantFps; /* if false, fps is decided by the input stream framerate. if true, fps is decided by set */
} OT_RECMNG_MuxerCfg;

typedef struct {
    OT_RECMNG_BufCfg bufCfg[OT_RECMNG_FILE_MAX_VIDEO_TRACK_CNT];
    OT_RECMNG_FileDataSrc dataSrc;
    td_s32 playFps; /* -1: use venc fps; >0: use assigned fps */
    OT_RECMNG_MuxerCfg muxerCfg;
} OT_RECMNG_FileAttr;

typedef struct {
    td_u32 recFileCnt;
    td_u32 independentThmCnt;
    td_char recFilename[OT_RECMNG_TASK_MAX_FILE_CNT][OT_APPCOMM_MAX_FILENAME_LEN];
    td_char independentThmName[OT_RECMNG_TASK_MAX_FILE_CNT][OT_APPCOMM_MAX_FILENAME_LEN];
} OT_RECMNG_Filename;

typedef td_s32 (*OT_RECMNG_GetFilenameCb)(OT_RECMNG_Filename *filename, const td_void *privData);

typedef struct {
    OT_RECMNG_GetFilenameCb getFilenameCb;
    td_void *privData;
} OT_RECMNG_GetFilename;

typedef enum {
    OT_RECMNG_THM_TYPE_INDEPENDENT = 0, /* independent file */
    OT_RECMNG_THM_TYPE_EMBEDDED,        /* embedded in record file */
    OT_RECMNG_THM_TYPE_NONE,            /* none thumbnail */
    OT_RECMNG_THM_TYPE_BUTT
} OT_RECMNG_ThmType;

typedef struct {
    td_u32 thmCnt;
    td_handle thmHdl[OT_RECMNG_TASK_MAX_FILE_CNT]; /* OT_INVALID_HANDLE: not support */
} OT_RECMNG_IndependentThmAttr;

typedef td_s32 (*OT_RECMNG_DelFileCb)(const td_char *filename);

typedef struct {
    td_bool isLoop;
    td_u32 queueSize; /* range: [OT_RECMNG_LOOP_MIN_QUEUE_SIZE, OT_RECMNG_LOOP_MAX_QUEUE_SIZE] */
    td_u32 fileIdx;   /* file index for loop strategy, range: [0, OT_RECMNG_TASK_MAX_FILE_CNT) */
    OT_RECMNG_DelFileCb delFileCb;
} OT_RECMNG_LoopRecAttr;

typedef struct {
    OT_REC_TYPE_E recType;
    union {
        OT_REC_NORMAL_ATTR_S normalAttr;
        OT_REC_LAPSE_ATTR_S lapseAttr;
    } recAttr;

    OT_REC_SPLIT_ATTR_S splitAttr;

    td_u32 fileCnt; /* file count in record task, range: [OT_RECMNG_TASK_MIN_FILE_CNT, OT_RECMNG_TASK_MAX_FILE_CNT] */
    OT_RECMNG_FileAttr fileAttr[OT_RECMNG_TASK_MAX_FILE_CNT];
    OT_RECMNG_GetFilename getFilename;

    OT_RECMNG_ThmType thmType;
    OT_RECMNG_IndependentThmAttr thmAttr;

    OT_RECMNG_LoopRecAttr loopAttr;

    td_u32 preRecTimeSec;
} OT_RECMNG_TaskAttr;

td_s32 SS_RECMNG_CreateTask(OT_RECMNG_TaskAttr *taskAttr, td_handle *taskHdl);

td_s32 SS_RECMNG_DestroyTask(td_handle taskHdl);

td_s32 SS_RECMNG_StartTask(td_handle taskHdl);

td_s32 SS_RECMNG_StopTask(td_handle taskHdl, td_bool isDropCache, td_bool isSyncStop);

td_s32 SS_RECMNG_ManualSplit(td_handle taskHdl, OT_REC_MANUAL_SPLIT_ATTR_S *manualSplitAttr, td_bool isAutoStop);

td_s32 SS_RECMNG_WritePrivData(td_handle privDataHdl, const OT_RECMNG_PrivData *privData, td_void *invokeData);

td_s32 SS_RECMNG_Init(const OT_RECMNG_MediaOps *mediaOps);

td_s32 SS_RECMNG_Deinit(td_void);

td_s32 SS_RECMNG_RegisterEvent(td_void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef SS_RECORDMNG_H */

