/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2024. All rights reserved.
 * Description: Outer definition for media comm
 * Author: Software Develop Team
 * Create: 2017-08-19
 */

#ifndef OT_MEDIA_COMM_DEFINE_H
#define OT_MEDIA_COMM_DEFINE_H

#include "ot_appcomm_ref_define.h"
#include "ot_mapi_comm_define.h"
#include "ot_mapi_disp_arch.h"
#include "ot_mapi_vcap_define.h"
#include "ot_mapi_vproc_define.h"
#include "ot_mapi_venc_define.h"
#include "ot_mapi_disp_define.h"
#include "ot_mapi_acap_define.h"
#include "ot_mapi_aenc_define.h"
#include "ot_mapi_adec_define.h"
#include "ot_mapi_aenc_adpt.h"
#include "ot_mapi_ao_define.h"
#include "ss_mapi_osd.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* error code define */
#define OT_MEDIA_EINVAL OT_REF_ERR_ID(OT_REF_MOD_MEDIA, OT_EINVAL)             /* Invalid argument */
#define OT_MEDIA_ENOTINIT OT_REF_ERR_ID(OT_REF_MOD_MEDIA, OT_ENOINIT)          /* Not inited */
#define OT_MEDIA_EUNSUPPORT OT_REF_ERR_ID(OT_REF_MOD_MEDIA, OT_EPAERM)         /* Unsupported */
#define OT_MEDIA_EINITIALIZED OT_REF_ERR_ID(OT_REF_MOD_MEDIA, OT_EINITIALIZED) /* re-initialized */
#define OT_MEDIA_EINTER OT_REF_ERR_ID(OT_REF_MOD_MEDIA, OT_EINTER)             /* inter failure */

/* media event define */
#define OT_EVENT_MEDIA_HDMI_IN OT_REF_EVENT_ID(OT_REF_MOD_MEDIA, 1)
#define OT_EVENT_MEDIA_HDMI_OUT OT_REF_EVENT_ID(OT_REF_MOD_MEDIA, 2)

#define OT_MEDIA_VCAP_CAM_MAX_CNT CONFIG_SENSOR_CNT /* max camera cnt */

#if (CONFIG_SENSOR_CNT < OT_MAPI_VCAP_MAX_DEV_NUM)
#define OT_MEDIA_VCAP_DEV_MAX_CNT CONFIG_SENSOR_CNT
#else
#define OT_MEDIA_VCAP_DEV_MAX_CNT OT_MAPI_VCAP_MAX_DEV_NUM
#endif

#define OT_MEDIA_VCAPDEV_PIPE_MAX_CNT 4
#define OT_MEDIA_VCAPPIPE_CHN_MAX_CNT OT_MAPI_VCAP_PIPE_MAX_CHN_NUM

#define OT_MEDIA_VPSS_MAX_CNT CONFIG_SENSOR_CNT
#define OT_MEDIA_VPSS_PORT_MAX_CNT OT_MAPI_VPROC_PHY_VPORT_MAX_NUM
#define OT_MEDIA_VPSS_EXTPORT_MAX_CNT 2

#if ((CONFIG_SENSOR_CNT * 6) < OT_MAPI_VENC_MAX_CHN_NUM)
#define OT_MEDIA_VENC_MAX_CNT (CONFIG_SENSOR_CNT * 6)
#else
#define OT_MEDIA_VENC_MAX_CNT OT_MAPI_VENC_MAX_CHN_NUM
#endif

#define OT_MEDIA_VENC_BIND_SRC_CNT 4
#define OT_MEDIA_VENC_FOR_DEPTH 4

#define OT_MEDIA_DISP_MAX_CNT 1

#if (CONFIG_SENSOR_CNT < OT_MAPI_DISP_WND_MAX_NUM)
#define OT_MEDIA_DISP_WND_MAX_CNT CONFIG_SENSOR_CNT
#else
#define OT_MEDIA_DISP_WND_MAX_CNT OT_MAPI_DISP_WND_MAX_NUM
#endif

#define OT_MEDIA_ACAP_MAX_CNT 1
#define OT_MEDIA_ACAP_CHN_MAX_CNT OT_MAPI_ACAP_CHN_MAX_NUM

#define OT_MEDIA_AENC_MAX_CNT 1
#define OT_MEDIA_ADEC_MAX_CNT 1
#define OT_MEDIA_AO_MAX_CNT 1
#define OT_MEDIA_AO_CHN_MAX_CNT 2
#define OT_MEDIA_ADEC_BIND_DST_CNT 2

#define OT_MEDIA_VBPOOLS_MAX_CNT 8
#define OT_MEDIA_OSD_MAX_CNT OT_MAPI_OSD_MAX_CNT
#define OT_MEDIA_SERDES_DEV_MAX_CNT 4

#define OT_MEDIA_DISP_VGS_BUFLEN 3

typedef enum {
    OT_MEDIA_VIDEOMOD_VCAP = 0,
    OT_MEDIA_VIDEOMOD_VPSS,
    OT_MEDIA_VIDEOMOD_VENC,
    OT_MEDIA_VIDEOMOD_DISP,
    OT_MEDIA_VIDEOMOD_NONE,
    OT_MEDIA_VIDEOMOD_BUTT
} OT_MEDIA_VideoMod;

typedef struct {
    OT_MEDIA_VideoMod bindedMod; /* binded video module: only support vcap/vpss */
    td_handle modHdl;            /* binded module handle: vcap-pipe | vproc-vpss */
    td_handle chnHdl;            /* binded module chn handle: vcap-pipechn | vproc-vpssport */
} OT_MEDIA_VideoModCfg;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of #ifndef OT_MEDIA_COMM_DEFINE_H */
