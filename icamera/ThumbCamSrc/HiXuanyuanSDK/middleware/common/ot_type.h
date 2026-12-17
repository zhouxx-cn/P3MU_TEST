/*
 * @Author: zhouxingxing zhouxinxin@ruision.com
 * @Date: 2026-12-16 18:14:22
 * @LastEditors: zhouxingxing zhouxinxin@ruision.com
 * @LastEditTime: 2026-12-17 14:44:34
 * @FilePath: /P3MU_TEST/icamera/ThumbCamSrc/HiXuanyuanSDK/sdk_compat/ot_type.h
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
/*
  Copyright (c), 2001-2025, Shenshu Tech. Co., Ltd.
 */

#ifndef OT_TYPE_H
#define OT_TYPE_H

#ifdef __KERNEL__

#include <linux/types.h>
#else

#include <stdint.h>
#endif
/* Kconfig 配置头已删除：源码实际使用的 CONFIG_* 全部由 makefile -D 提供
 * （CONFIG_RECORDMNG_MP4/CONFIG_MUXER/CONFIG_DEMUXER/CONFIG_DTCF/
 *   CONFIG_FILEMNG_DTCF/CONFIG_SENSOR_CNT；TS 与 MMZ 分支以不定义禁用） */

#ifdef __cplusplus
#if __cplusplus
extern "C"
{
#endif
#endif /* __cplusplus */

#ifndef NULL
#define NULL 0L
#endif

#define TD_NULL 0L
#define TD_SUCCESS 0
#define TD_FAILURE (-1)

typedef unsigned char td_uchar;
typedef unsigned char td_u8;
typedef unsigned short td_u16;
typedef unsigned int td_u32;
typedef unsigned long td_ulong;

typedef char td_char;
typedef signed char td_s8;
typedef short td_s16;
typedef int td_s32;
typedef long td_slong;

typedef float td_float;
typedef double td_double;

typedef void td_void;

typedef unsigned long long td_u64;
typedef long long td_s64;

#ifdef CONFIG_PHYS_ADDR_BIT_WIDTH_64
typedef unsigned long long td_phys_addr_t;
#else
typedef unsigned int td_phys_addr_t;
#endif

typedef td_u32 td_handle;
typedef uintptr_t td_uintptr_t;
typedef unsigned int td_fr32;

typedef enum
{
    TD_FALSE = 0,
    TD_TRUE = 1,
} td_bool;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */

#endif /* OT_TYPE_H */
