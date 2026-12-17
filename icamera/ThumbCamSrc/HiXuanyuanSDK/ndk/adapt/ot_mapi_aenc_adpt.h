/**
* Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
*
* @file      ot_mapi_aenc_adpt.h
* @brief     aenc encoder adapt module.
* @date      2018-2-6
*/

#ifndef __OT_MAPI_AENC_ADPT_H__
#define __OT_MAPI_AENC_ADPT_H__

#include "ot_mapi_comm_define.h"
#include "ot_mapi_audio_adapt_define.h"
#include "ot_aacenc.h"
#include "ot_common_aenc.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     AENC ADPT */
/** @{ */ /** <!-- [AENC ADPT] */

/** Macro define */
#define OT_MAPI_AENC_AACLD_SAMPLES_PER_FRAME   512 /** samples per frame for AACLD */
#define OT_MAPI_AENC_AACLC_SAMPLES_PER_FRAME   1024 /** samples per frame for AACLC */
#define OT_MAPI_AENC_AACPLUS_SAMPLES_PER_FRAME 2048 /** samples per frame for aacPlus */

#define OT_MAPI_AENC_MAX_AAC_MAINBUF_SIZE (768 * 2) /** max length of AAC stream by bytes */

/** Struct */
typedef enum {
    OT_MAPI_AAC_TYPE_AACLC = 0,    /* AAC LC */
    OT_MAPI_AAC_TYPE_EAAC = 1,     /* eAAC  (HEAAC or AAC+  or aacPlusV1) */
    OT_MAPI_AAC_TYPE_EAACPLUS = 2, /* eAAC+ (AAC++ or aacPlusV2) */
    OT_MAPI_AAC_TYPE_AACLD = 3,
    OT_MAPI_AAC_TYPE_AACELD = 4,
    OT_MAPI_AAC_TYPE_BUTT,
} OT_MAPI_AENC_AacType;

typedef enum {
    OT_MAPI_AAC_BPS_8K  = 8000,
    OT_MAPI_AAC_BPS_16K = 16000,
    OT_MAPI_AAC_BPS_22K = 22000,
    OT_MAPI_AAC_BPS_24K = 24000,
    OT_MAPI_AAC_BPS_32K = 32000,
    OT_MAPI_AAC_BPS_48K = 48000,
    OT_MAPI_AAC_BPS_64K = 64000,
    OT_MAPI_AAC_BPS_96K = 96000,
    OT_MAPI_AAC_BPS_128K = 128000,
    OT_MAPI_AAC_BPS_256K = 256000,
    OT_MAPI_AAC_BPS_320K = 320000,
    OT_MAPI_AAC_BPS_BUTT
} OT_MAPI_AENC_AacBps;

/*
    AAC Commendatory Parameter:
    Sampling Rate(HZ)   LC BitRate(Kbit/s)  EAAC BitRate (Kbit/s)   EAAC+ BitRate (Kbit/s)
    48000               128                 48                      32  24
    44100               128                 48                      32  24
    32000               96                  22                      16
    24000               64
    22050               64
    16000               48
*/
typedef enum {
    OT_MAPI_AAC_TRANS_TYPE_ADTS = 0, /* ADTS */
    OT_MAPI_AAC_TRANS_TYPE_LOAS = 1, /* LOAS */
    OT_MAPI_AAC_TRANS_TYPE_LATM_MCP1 = 2, /* LATM_MCP1 */
    OT_MAPI_AAC_TRANS_TYPE_BUTT
} OT_MAPI_AENC_AacTransType;

typedef struct {
    OT_MAPI_AENC_AacType aacType;         /* AAC profile type */
    OT_MAPI_AENC_AacBps bitRate;          /* AAC bitrate (LC:48~128, EAAC:22~48, EAAC+:16~32) */
    OT_MAPI_AUDIO_SampleRate sampleRate;  /* AAC sample rate (LC:16~48, EAAC:32~48, EAAC+:32~48) */
    OT_MAPI_AUDIO_BitWidth bitWidth;      /* AAC bit width (only support 16bit) */
    OT_MAPI_AUDIO_SoundMode soundMode;    /* sound type of inferent audio frame */
    OT_MAPI_AENC_AacTransType transType;  /* AAC Trans type */
    TD_S16 bandWidth; /* targeted audio bandwidth in Hz (0 or 1000~enSmpRate/2), the default is 0 */
} OT_MAPI_AENC_AacAttr;

#define OT_MAPI_AENC_MAX_MAINBUF_SIZE 2048 /* mp3 minium size of output buffer. UNIT:bytes */

typedef enum {
    OT_MAPI_MP3_BPS_32K     = 32000,
    OT_MAPI_MP3_BPS_40K     = 40000,
    OT_MAPI_MP3_BPS_48K     = 48000,
    OT_MAPI_MP3_BPS_56K     = 56000,
    OT_MAPI_MP3_BPS_64K     = 64000,
    OT_MAPI_MP3_BPS_80K     = 80000,
    OT_MAPI_MP3_BPS_96K     = 96000,
    OT_MAPI_MP3_BPS_112K    = 112000,
    OT_MAPI_MP3_BPS_128K    = 128000,
    OT_MAPI_MP3_BPS_160K    = 160000,
    OT_MAPI_MP3_BPS_192K    = 192000,
    OT_MAPI_MP3_BPS_224K    = 224000,
    OT_MAPI_MP3_BPS_256K    = 256000,
    OT_MAPI_MP3_BPS_320K    = 320000,
} OT_MAPI_AENC_Mp3Bps;

typedef struct {
    OT_MAPI_AUDIO_SampleRate sampleRate; /* sample rate, support [8k, 48k] */
    OT_MAPI_AUDIO_BitWidth   bitWidth; /* bit width (only support 16bit) */
    OT_MAPI_AUDIO_SoundMode  soundMode; /* sound mode of inferent audio frame */

    OT_MAPI_AENC_Mp3Bps bitRate; /* encode bitrate. */
    TD_U32              quality; /* encode bitstream quality, support[0, 9].
                                    0:  Highest quality, very slow;
                                    9:  Poor quality, but fast. default 7. */
} OT_MAPI_AENC_Mp3Attr;

/** @} */ /** <!-- ==== AENC ADPT End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif
