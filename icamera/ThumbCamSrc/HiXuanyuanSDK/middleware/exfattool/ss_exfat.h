/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2025. All rights reserved.
 */
#ifndef OT_EXFAT_H
#define OT_EXFAT_H
#include <stdbool.h>

#define OT_EXFAT_SUCCESS                      0     /* Success                              */
#define OT_ERR_EXFAT_ILLEGAL_PARAM            0x201 /* Illegal param                        */
#define OT_ERR_EXFAT_OPEN_FAILURE             0x202 /* Open operation error                 */
#define OT_ERR_EXFAT_READ_FAILURE             0x203 /* Read FATs informations error         */
#define OT_ERR_EXFAT_WRITE_FAILURE            0x204 /* Update FATs informations error       */
#define OT_ERR_EXFAT_NOT_ENOUGH_MEMORY        0x205 /* Not enough memory when fsck         */
#define OT_ERR_EXFAT_FSTYPE_UNSUPPORT         0x206 /* File System type not support         */
#define OT_ERR_EXFAT_FS_EXCEPTION             0x207 /* FS exception and cannot repair  */
#define OT_ERR_EXFAT_FRAGMENT_SEVERELY        0x208 /* FATs Fragment severely               */
#define OT_ERR_EXFAT_DEVICE_EXCEPTION         0x209 /* Device is exception so can not format a exfat file system */
#define OT_ERR_EXFAT_SYSTEM_CALL_FAILURE      0x210 /* System call failure */
#define OT_ERR_EXFAT_NOT_64K_CLUSTER          0x211 /* Cluster size is not 64K */

#define OT_EXFAT_DISK_LABEL_LEN                     15    /* len of label name */
/**
 * @brief check the fsystem file.
 * @param[in]path : the path name for check
 * on success, 0 is returned. On error, error code returned
*/

typedef enum {
    OT_EXFATTOOL_CHECK_MODE_ALWAYS = 0x00,  /* Check FS exception always */
    OT_EXFATTOOL_CHECK_MODE_DIRTY,          /* Check FS exception when FS is dirty */
    OT_EXFATTOOL_CHECK_MODE_ALWAYS_MAIN_FAT, /* Check FS exception on the basis of main fat always */
    OT_EXFATTOOL_CHECK_MODE_DIRTY_MAIN_FAT, /* Check FS exception on the basis of main fat when FS is dirty */
    OT_EXFATTOOL_CHECK_MODE_BUTT            /* others */
} OT_EXFATTOOL_CHECK_MODE_E;

typedef enum {
    OT_EXFATTOOL_FORMAT_MODE_ADVANCED = 0x00,  /* Advanced format */
    OT_EXFATTOOL_FORMAT_MODE_DISCARD,          /* Discard the partition and advanced format */
    OT_EXFATTOOL_FORMAT_MODE_BUTT             /* others */
} OT_EXFATTOOL_FORMAT_MODE_E;

typedef struct {
    OT_EXFATTOOL_CHECK_MODE_E enMode;                        /* file system check mode */
    unsigned int u32FragmentThr;                         /* inverse proportion to the fragment  degree */
    unsigned int parts;                                  /* file system check number of gradation */
} OT_EXFATTOOL_CHECK_CFG_S;


typedef struct {
    OT_EXFATTOOL_FORMAT_MODE_E enMode;                        /* fscheck mode */
    unsigned int u32ClusterSize;                         /* cluster size,unit Byte */
    bool enable4KAlignCheck;                           /* 4K align check enable or disable flag */
    char diskLabel[OT_EXFAT_DISK_LABEL_LEN];                 /* disk volume label name */
    unsigned int parts;                                /* file system format number of gradation */
} OT_EXFATTOOL_FORMAT_CFG_S;

int SS_EXFAT_Check(const char *path, OT_EXFATTOOL_CHECK_CFG_S *checkCfg);
int SS_EXFAT_Format(const char *path, OT_EXFATTOOL_FORMAT_CFG_S *formatCfg);
#endif
