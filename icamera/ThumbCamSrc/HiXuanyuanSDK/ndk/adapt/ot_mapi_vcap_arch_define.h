/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2021-2022. All rights reserved.
 *
 * @file   ot_mapi_vcap_arch_define.h
 * @brief   comm mapi adapt mpi struct declaration
 * @date  2021-12-23
 */
#ifndef OT_MAPI_VCAP_ARCH_DEFINE_H
#define OT_MAPI_VCAP_ARCH_DEFINE_H

#include "ot_mipi_rx.h"
#include "ss_mpi_isp.h"
#include "ss_mpi_vi.h"
#include "ss_mpi_ae.h"
#include "ss_mpi_snap.h"
#include "ot_mw_type.h"

#ifdef SUPPORT_GYRO
#include "ot_common_motionfusion.h"
#include "ot_common_motionsensor.h"
#endif

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_MAPI_VCAP_CMP_PARAM_SIZE  OT_VI_COMPRESS_PARAM_SIZE

#define OT_MAPI_VCAP_MSENSOR_GRADIENT    OT_MSENSOR_GRADIENT

#define OT_MAPI_VCAP_MSENSOR_TEMP_GYRO   OT_MSENSOR_TEMP_GYRO
#define OT_MAPI_VCAP_MSENSOR_TEMP_ACC    OT_MSENSOR_TEMP_ACC
#define OT_MAPI_VCAP_MSENSOR_TEMP_MAGN   OT_MSENSOR_TEMP_MAGN
#define OT_MAPI_VCAP_MSENSOR_TEMP_ALL    OT_MSENSOR_TEMP_GYRO

#define OT_MAPI_VCAP_MSENSOR_DEVICE_GYRO OT_MSENSOR_DEVICE_GYRO
#define OT_MAPI_VCAP_MSENSOR_DEVICE_ACC  OT_MSENSOR_DEVICE_ACC
#define OT_MAPI_VCAP_MSENSOR_DEVICE_MAGN OT_MSENSOR_DEVICE_MAGN
#define OT_MAPI_VCAP_MSENSOR_DEVICE_ALL  OT_MSENSOR_DEVICE_ALL

#define OT_MAPI_VCAP_ISP_FUSION_RHR_FRAME_NUM  OT_ISP_WDR_MAX_FRAME_NUM

#define OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM OT_ISP_AUTO_ISO_NUM
#define OT_MAPI_VCAP_ISP_WDR_RATIO_NUM         OT_ISP_WDR_RATIO_NUM

typedef enum {
    OT_MAPI_VCAP_WDR_MODE_NONE = 0,
    OT_MAPI_VCAP_WDR_MODE_BUILT_IN,
    OT_MAPI_VCAP_WDR_MODE_QUDRA,
    OT_MAPI_VCAP_WDR_MODE_2To1_LINE,
    OT_MAPI_VCAP_WDR_MODE_2To1_FRAME,
    OT_MAPI_VCAP_WDR_MODE_3To1_LINE,
    OT_MAPI_VCAP_WDR_MODE_3To1_FRAME,
    OT_MAPI_VCAP_WDR_MODE_4To1_LINE,
    OT_MAPI_VCAP_WDR_MODE_4To1_FRAME,

    OT_MAPI_VCAP_WDR_MODE_BUTT,
} OT_MAPI_VCAP_WdrMode;

typedef enum {
    OT_MAPI_VCAP_MODE_BT656 = 0,          /* BT.656 mode */
    OT_MAPI_VCAP_MODE_BT601,              /* BT.601 mode */
    OT_MAPI_VCAP_MODE_DIGITAL_CAMERA,     /* Digital Camera mode */
    OT_MAPI_VCAP_MODE_BT1120,             /* BT.1120 mode */
    OT_MAPI_VCAP_MODE_MIPI,               /* MIPI RAW mode */
    OT_MAPI_VCAP_MODE_MIPI_YUV420_NORM,   /* MIPI YUV420 mode */
    OT_MAPI_VCAP_MODE_MIPI_YUV420_LEGACY, /* MIPI YUV420 legacy mode */
    OT_MAPI_VCAP_MODE_MIPI_YUV422,        /* MIPI YUV422 mode */
    OT_MAPI_VCAP_MODE_INTF_MODE_THERMO,   /* Thermo mode */

    OT_MAPI_VCAP_MODE_ODE_BUTT
} OT_MAPI_VCAP_IntfMode;

typedef enum {
    OT_MAPI_VCAP_INPUT_MODE_MIPI = 0x0,    /* mipi */
    OT_MAPI_VCAP_INPUT_MODE_SUBLVDS = 0x1, /* SUB_LVDS */
    OT_MAPI_VCAP_INPUT_MODE_LVDS = 0x2,    /* LVDS */
    OT_MAPI_VCAP_INPUT_MODE_HISPI = 0x3,   /* HISPI */

    OT_MAPI_VCAP_INPUT_MODE_BUTT
} OT_MAPI_VCAP_InputMode;

typedef enum {
    OT_MAPI_VCAP_FRAME_INTERRUPT_START,
    OT_MAPI_VCAP_FRAME_INTERRUPT_EARLY,
    OT_MAPI_VCAP_FRAME_INTERRUPT_EARLY_END,
    OT_MAPI_VCAP_FRAME_INTERRUPT_EARLY_ONE_BUF,
    OT_MAPI_VCAP_FRAME_INTERRUPT_EARLY_END_ONE_BUF,

    OT_MAPI_VCAP_FRAME_INTERRUPT_BUTT,
} OT_MAPI_VCAP_FrameInterruptType;

typedef struct {
    TD_U8 mdThrLowGain;
    TD_U8 mdThrHigGain;
} OT_MAPI_VCAP_IspFsWdrManualAttr;

typedef struct {
    TD_U8 mdThrLowGain[OT_MAPI_VCAP_ISP_WDR_RATIO_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
    TD_U8 mdThrHigGain[OT_MAPI_VCAP_ISP_WDR_RATIO_NUM][OT_MAPI_VCAP_ISP_AUTO_ISO_STRENGTH_NUM];
} OT_MAPI_VCAP_IspFsWdrAutoAttr;

typedef enum {
    OT_MAPI_VCAP_ISP_OP_TYPE_AUTO    = 0,
    OT_MAPI_VCAP_ISP_OP_TYPE_MANUAL  = 1,

    OT_MAPI_VCAP_ISP_OP_TYPE_BUTT
} OT_MAPI_VCAP_IspOpType;

typedef struct {
    TD_BOOL shortExpoChk;     /* Range:[0x0,0x1];Format:1.0; */
    TD_U16  shortCheckThd;   /* Range:[0x0,0xFFF];Format:12.0 */
    TD_BOOL mdRefFlicker;
    TD_U8 mdtStillThd;     /* Range:[0x0,0xFE];Format:8.0 */
    TD_U8 mdtFullThd;      /* Range:[0x0,0xFE];Format:8.0,Only used for 3559AV100 */
    TD_U8 mdtLongBlend;    /* Range:[0x0,0xFE] */
    OT_MAPI_VCAP_IspOpType opType;
    OT_MAPI_VCAP_IspFsWdrManualAttr manualAttr;
    OT_MAPI_VCAP_IspFsWdrAutoAttr autoAttr;
} OT_MAPI_VCAP_IspFsWdrMdtAttr;

typedef struct {
    TD_BOOL motionComp;
    TD_BOOL forceLongCoarse;
    TD_U16 shortThr;
    TD_U16 longThr;
    TD_BOOL forceLong;
    TD_U16 forceLongLowThr;
    TD_U16 forceLongHigThr;
    OT_MAPI_VCAP_IspFsWdrMdtAttr wdrMdt;
    TD_U16 forceLongCoarseLowThr;
    TD_U16 forceLongcoarseHigThr;
} OT_MAPI_VCAP_IspWdrCombineAttr;

typedef struct {
    /* Range:[0x0,0x3FFF];Format:14.0;The threshold of the 4 frame */
    TD_U16 fusionThr[OT_MAPI_VCAP_ISP_FUSION_RHR_FRAME_NUM];
} OT_MAPI_VCAP_IspFusionAttr;

typedef enum {
    OT_MAPI_VCAP_MERGE_WDR_MODE      = 0,
    OT_MAPI_VCAP_MERGE_FUSION_MODE   = 1,

    OT_MAPI_VCAP_MERGE_BUTT
} OT_MAPI_VCAP_IspWdrMergeMode;

typedef struct {
    OT_MAPI_VCAP_IspWdrMergeMode wdrMergeMode;
    OT_MAPI_VCAP_IspWdrCombineAttr wdrCombine;
    OT_MAPI_VCAP_IspFusionAttr fusion;
} OT_MAPI_VCAP_IspWdrFsAttr;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MAPI_VCAP_ARCH_DEFINE_H */
