/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2023. All rights reserved.
 * Description: describe common error code defination.
 * Author: Software Develop Team
 * Create: 2018-1-10
 */

#ifndef OT_APPCOMM_ERRNO_DEFINE_H
#define OT_APPCOMM_ERRNO_DEFINE_H

#include "ot_type.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

/* custom error code */
#define OT_ERRNO_COMMON_BASE 0
#define OT_ERRNO_COMMON_COUNT 0x100

#define OT_EUNKNOWN (OT_ERRNO_COMMON_BASE + 0x01)
#define OT_EOTHER (OT_ERRNO_COMMON_BASE + 0x02)
#define OT_EINTER (OT_ERRNO_COMMON_BASE + 0x03)
#define OT_EVERSION (OT_ERRNO_COMMON_BASE + 0x04)
#define OT_EPAERM (OT_ERRNO_COMMON_BASE + 0x05)
#define OT_EINVAL (OT_ERRNO_COMMON_BASE + 0x06)
#define OT_ENOINIT (OT_ERRNO_COMMON_BASE + 0x07)
#define OT_ENOTREADY (OT_ERRNO_COMMON_BASE + 0x08)
#define OT_ENORES (OT_ERRNO_COMMON_BASE + 0x09)
#define OT_EEXIST (OT_ERRNO_COMMON_BASE + 0x0A)
#define OT_ELOST (OT_ERRNO_COMMON_BASE + 0x0B)
#define OT_ENOOP (OT_ERRNO_COMMON_BASE + 0x0C)
#define OT_EBUSY (OT_ERRNO_COMMON_BASE + 0x0D)
#define OT_EIDLE (OT_ERRNO_COMMON_BASE + 0x0E)
#define OT_EFULL (OT_ERRNO_COMMON_BASE + 0x0F)
#define OT_EEMPTY (OT_ERRNO_COMMON_BASE + 0x10)
#define OT_EUNDERFLOW (OT_ERRNO_COMMON_BASE + 0x11)
#define OT_EOVERFLOW (OT_ERRNO_COMMON_BASE + 0x12)
#define OT_EACCES (OT_ERRNO_COMMON_BASE + 0x13)
#define OT_EINTR (OT_ERRNO_COMMON_BASE + 0x14)
#define OT_ECONTINUE (OT_ERRNO_COMMON_BASE + 0x15)
#define OT_EOVER (OT_ERRNO_COMMON_BASE + 0x16)
#define OT_EINITIALIZED (OT_ERRNO_COMMON_BASE + 0x17)

/* custom error code */
#define OT_ERRNO_CUSTOM_BASE (OT_ERRNO_COMMON_BASE + OT_ERRNO_COMMON_COUNT)

/* app error code base : [28bit~31bit] unique */
#define OT_APPCOMM_ERRCODE_BASE 0x80000000L

/*
 * app error code rule | base(4bit) | subsystem(8bit) | module(8bit) | errno(12bit) |
 * subsystem : unique in system
 * module    : unique in subsystem
 * errno     : unique in module
 */
#ifdef WF3861LV100
#define OT_APPCOMM_ERRCODE_DEFINE(module, errno) ((td_s32)((OT_APPCOMM_ERRCODE_BASE) | ((module) << 20) | (errno)))
#else
#define OT_APPCOMM_ERRCODE_DEFINE(subsystem, module, errno) \
    ((td_s32)((OT_APPCOMM_ERRCODE_BASE) | ((subsystem) << 20) | ((module) << 12) | (errno)))
#endif

/* app subsystem define */
typedef enum {
    OT_SUBSYSTEM_HAL = 0,
    OT_SUBSYSTEM_MAPI,
    OT_SUBSYSTEM_UTILS,
    OT_SUBSYSTEM_COMPONENT,
    OT_SUBSYSTEM_REF,
    OT_SUBSYSTEM_BUTT
} OT_APPCOMM_Subsystem;

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* OT_APPCOMM_ERRNO_DEFINE_H */
