/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2025. All rights reserved.
 * Description: application common header.
 * Author: Software Develop Team
 * Create: 2017-12-12
 */
#ifndef OT_APPCOMM_REF_DEFINE_H
#define OT_APPCOMM_REF_DEFINE_H

#include <stdlib.h>
#include <time.h>
#include "ot_appcomm_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

/* Appfs Root Path */
#define OT_APPFS_PATH "/app"
/* Appfs Komod Path */
#define OT_APPFS_KOMOD_PATH OT_APPFS_PATH "/komod"
/* Appfs lib Path */
#define OT_APP_LIB_PATH OT_APPFS_PATH "/lib"
/* Sharefs Root Path */
#define OT_SHAREFS_ROOT_PATH OT_APPFS_PATH "/sharefs"

/* reference subsystem event id define macro */
#define OT_REF_EVENT_ID(module, event) OT_APPCOMM_EVENTID_DEFINE(OT_SUBSYSTEM_REF, module, event)

/* reference error code define macro */
#define OT_REF_ERR_ID(module, err) OT_APPCOMM_ERRCODE_DEFINE(OT_SUBSYSTEM_REF, module, err)

typedef enum {
    OT_REF_MOD_MEDIA = 0x00,
    OT_REF_MOD_SCENE = 0x01,
    OT_REF_MOD_RECMNG = 0x02,
    OT_REF_MOD_PHOTOMNG = 0x03,
    OT_REF_MOD_FILEMNG = 0x04,
    OT_REF_MOD_USB = 0x05,
    OT_REF_MOD_LIVESRV = 0x06,
    OT_REF_MOD_WEBSRV = 0x07,
    OT_REF_MOD_CONFACCESS = 0x08,
    OT_REF_MOD_PM = 0x09,
    OT_REF_MOD_SYSTEM = 0x0A,
    OT_REF_MOD_RAWCAP = 0x0B,
    OT_REF_MOD_UPGRADE = 0x0C,
    OT_REF_MOD_VIDEODETECT = 0x0D,
    OT_REF_MOD_VIDEOPROCESS = 0x0E,
    OT_REF_MOD_VIDEOANALYSIS_MD = 0x20,
    OT_REF_MOD_VIDEOANALYSIS_ADAS = 0x21,
    OT_REF_MOD_STORAGEMNG = 0x30,
    OT_REF_MOD_KEYMNG = 0x31,
    OT_REF_MOD_GAUGEMNG = 0x32,
    OT_REF_MOD_GSENSORMNG = 0x33,
    OT_REF_MOD_LEDMNG = 0x34,
    OT_REF_MOD_AHDMNG = 0x35,
    OT_REF_MOD_GPSMNG = 0x36,
    OT_REF_MOD_AACMNG = 0x37,
    OT_REF_MOD_WATCHDOGMNG = 0x38,
    OT_REF_MOD_DEPTH = 0x39,
    OT_REF_MOD_OBST = 0x3A,
    OT_REF_MOD_VIOMNG = 0x3B,
    OT_REF_MOD_SMARTPQ = 0x3C,
    OT_REF_MOD_DATACAP = 0x3D,
    OT_REF_MOD_OBJECTTRACK = 0x3E,
    OT_REF_MOD_IMGENHANCE = 0x3F,
    OT_REF_MOD_TUNNEL_SMARTAE = 0x40,
    OT_REF_MOD_ALGADAPTER_ADAS = 0x81,

    OT_REF_MOD_PARAM = 0xC0,
    OT_REF_MOD_STATEMNG = 0xC1,
    OT_REF_MOD_USBCTRL = 0xC2,
    OT_REF_MOD_UI = 0xC3,
    OT_REF_MOD_NETCTRL = 0xC4,
    OT_REF_MOD_INIT = 0xC5,
    OT_REF_MOD_IVA = 0xC6,
    OT_REF_MOD_STANDBY = 0xC7,
    OT_REF_MOD_WIFIMNG = 0xC8,
    OT_REF_MOD_TAKEPHOTO = 0xC9,
    OT_REF_MOD_BUTT = 0xFF
} OT_REF_Module;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* End of #ifndef OT_APPCOMM_REF_DEFINE_H */
