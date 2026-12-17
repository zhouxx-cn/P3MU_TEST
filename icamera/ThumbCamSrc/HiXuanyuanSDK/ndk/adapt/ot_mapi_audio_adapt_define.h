/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2019. All rights reserved.
 *
 * @file    ot_mapi_audio_adapt_define.h
 * @brief   audio mapi adapt mpi struct declaration
 * @date  2019-3-26
 */
#ifndef __OT_MAPI_AUDIO_ADAPT_DEFINE_H__
#define __OT_MAPI_AUDIO_ADAPT_DEFINE_H__

#include "ot_mapi_comm_adapt_define.h"
#include "ot_common_aio.h"


#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */


#define OT_MAPI_AUDIO_STEREO_SOUND_MODE_CHN_CNT 2
#define OT_MAPI_AUDIO_MONO_SOUND_MODE_CHN_CNT   1

#define OT_MAPI_AI_TALKVQEV2_MASK_PNR       0x1
#define OT_MAPI_AI_TALKVQEV2_MASK_NR        0x2
#define OT_MAPI_AI_TALKVQEV2_MASK_EQ        0x4
#define OT_MAPI_AI_TALKVQEV2_MASK_AGC       0x8
#define OT_MAPI_AI_TALKVQEV2_MASK_DRC       0x10
#define OT_MAPI_AI_TALKVQEV2_MASK_LIMITER   0x20
#define OT_MAPI_AI_TALKVQEV2_MASK_DEREVERB  0x40
#define OT_MAPI_AI_TALKVQEV2_MASK_FMP       0x80
#define OT_MAPI_AI_TALKVQEV2_MASK_WNR       0x100

#define OT_MAPI_AI_RECORDVQE_MASK_HPF       0x1
#define OT_MAPI_AI_RECORDVQE_MASK_RNR       0x2
#define OT_MAPI_AI_RECORDVQE_MASK_HDR       0x4
#define OT_MAPI_AI_RECORDVQE_MASK_DRC       0x8
#define OT_MAPI_AI_RECORDVQE_MASK_EQ        0x10
#define OT_MAPI_AI_RECORDVQE_MASK_AGC       0x20

#define OT_MAPI_AI_TALKVQE_MASK_HPF     0x1
#define OT_MAPI_AI_TALKVQE_MASK_AEC     0x2
#define OT_MAPI_AI_TALKVQE_MASK_AGC     0x8
#define OT_MAPI_AI_TALKVQE_MASK_EQ      0x10
#define OT_MAPI_AI_TALKVQE_MASK_ANR     0x20

#define OT_MAPI_AO_VQE_MASK_HPF         0x1
#define OT_MAPI_AO_VQE_MASK_ANR         0x2
#define OT_MAPI_AO_VQE_MASK_AGC         0x4
#define OT_MAPI_AO_VQE_MASK_EQ          0x8


/************* audio comm struct *************/
typedef enum {
    OT_MAPI_AUDIO_SAMPLE_RATE_8000  = 8000,   /* 8K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_12000 = 12000,  /* 12K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_11025 = 11025,  /* 11.025K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_16000 = 16000,  /* 16K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_22050 = 22050,  /* 22.050K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_24000 = 24000,  /* 24K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_32000 = 32000,  /* 32K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_44100 = 44100,  /* 44.1K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_48000 = 48000,  /* 48K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_64000 = 64000,  /* 64K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_96000 = 96000,  /* 96K samplerate */
    OT_MAPI_AUDIO_SAMPLE_RATE_BUTT,
} OT_MAPI_AUDIO_SampleRate;

typedef enum {
    OT_MAPI_AUDIO_BIT_WIDTH_8  = 0,  /* 8bit width */
    OT_MAPI_AUDIO_BIT_WIDTH_16 = 1,  /* 16bit width */
    OT_MAPI_AUDIO_BIT_WIDTH_24 = 2,  /* 24bit width */
    OT_MAPI_AUDIO_BIT_WIDTH_BUTT,
} OT_MAPI_AUDIO_BitWidth;

typedef enum  {
    OT_MAPI_AIO_MODE_I2S_MASTER = 0,  /* AIO I2S master mode */
    OT_MAPI_AIO_MODE_I2S_SLAVE,       /* AIO I2S slave mode */
    OT_MAPI_AIO_MODE_PCM_SLAVE_STD,   /* AIO PCM slave standard mode */
    OT_MAPI_AIO_MODE_PCM_SLAVE_NSTD,  /* AIO PCM slave non-standard mode */
    OT_MAPI_AIO_MODE_PCM_MASTER_STD,  /* AIO PCM master standard mode */
    OT_MAPI_AIO_MODE_PCM_MASTER_NSTD, /* AIO PCM master non-standard mode */
    OT_MAPI_AIO_MODE_BUTT
} OT_MAPI_AIO_WorkMode;

typedef enum {
    OT_MAPI_AUDIO_SOUND_MODE_MONO   = 0,  /* mono */
    OT_MAPI_AUDIO_SOUND_MODE_STEREO = 1,  /* stereo */
    OT_MAPI_AUDIO_SOUND_MODE_BUTT
} OT_MAPI_AUDIO_SoundMode;

typedef enum {
    OT_MAPI_AUDIO_TRACK_NORMAL      = 0,
    OT_MAPI_AUDIO_TRACK_BOTH_LEFT   = 1,
    OT_MAPI_AUDIO_TRACK_BOTH_RIGHT  = 2,
    OT_MAPI_AUDIO_TRACK_EXCHANGE    = 3,
    OT_MAPI_AUDIO_TRACK_MIX         = 4,
    OT_MAPI_AUDIO_TRACK_LEFT_MUTE   = 5,
    OT_MAPI_AUDIO_TRACK_RIGHT_MUTE  = 6,
    OT_MAPI_AUDIO_TRACK_BOTH_MUTE   = 7,
    OT_MAPI_AUDIO_TRACK_BUTT
} OT_MAPI_AUDIO_TrackMode;

typedef enum {
    OT_MAPI_ACODEC_MIXER_IN0   = 0x0,
    OT_MAPI_ACODEC_MIXER_IN1   = 0x1,
    OT_MAPI_ACODEC_MIXER_IN_D  = 0x2,
    OT_MAPI_ACODEC_MIXER_BUTT,
} OT_MAPI_AIO_AcodecMixer;

typedef enum {
    OT_MAPI_AIO_I2STYPE_INNERCODEC = 0, /* AIO I2S connect inner audio CODEC */
    OT_MAPI_AIO_I2STYPE_INNERHDMI,      /* AIO I2S connect Inner HDMI */
    OT_MAPI_AIO_I2STYPE_EXTERN,         /* AIO I2S connect extern hardware */
} OT_MAPI_AIO_I2sType;

typedef ot_audio_frame OT_MAPI_AUDIO_Frame;

typedef struct {
    TD_U8 MAPI_ALIGN_ATTRIBUTE *stream;  /* the virtual address of stream */
    TD_U64 MAPI_ALIGN_ATTRIBUTE phyAddr; /* the physics address of stream */
    TD_U32 len;                          /* stream lenth, by bytes */
    TD_U64 timeStamp;                    /* frame time stamp */
    TD_U32 seq;                          /* frame seq,if stream is not a valid frame,u32Seq is 0 */
} OT_MAPI_AUDIO_Stream;

typedef enum {
    OT_MAPI_VQE_WORKSTATE_COMMON  = 0,
    OT_MAPI_VQE_WORKSTATE_MUSIC   = 1,
    OT_MAPI_VQE_WORKSTATE_NOISY   = 2
} OT_MAPI_AUDIO_WorkState;

/********** acap struct *************/
typedef struct {
    OT_MAPI_AUDIO_Frame refFrame; /* aec reference audio frame */
    TD_BOOL             valid;    /* whether frame is valid */
    TD_BOOL             sysBind;  /* whether is sysbind */
} OT_MAPI_AEC_Frame;

/********** aenc struct *************/
typedef struct {
    TD_U32 resv;            /* reserve item */
} OT_MAPI_AENC_G711Attr;

typedef struct {
    TD_U32 resv;            /* reserve item */
} OT_MAPI_AENC_LpcmAttr;

/********** adec struct *************/
typedef enum {
    OT_MAPI_ADEC_MODE_PACK = 0,  /* require input is valid dec pack(a
                                    complete frame encode result),
                                    e.g.the stream get from AENC is a
                                    valid dec pack, the stream know actually
                                    pack len from file is also a dec pack.
                                    this mode is high-performative */
    OT_MAPI_ADEC_MODE_STREAM,  /* input is stream, low-performative,
                                  if you couldn't find out whether a stream is
                                  vaild dec pack, you could use
                                  this mode */
    OT_MAPI_ADEC_MODE_BUTT
} OT_MAPI_ADEC_Mode;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef __OT_MAPI_COMM_ADAPT_DEFINE_H_ */
