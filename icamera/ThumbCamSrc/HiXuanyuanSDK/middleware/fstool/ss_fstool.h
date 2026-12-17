/*
 * Copyright (c) Shenshu Technologies CO., LIMITED.
 */

#ifndef OT_FSTOOL_H
#define OT_FSTOOL_H

#include <sys/types.h>
#include <stdbool.h>

#define OT_FSTOOL_SUCCESS                      0     /* Success                              */
#define OT_ERR_FSTOOL_ILLEGAL_PARAM            0x201 /* Illegal param                        */
#define OT_ERR_FSTOOL_OPEN_FAILURE             0x202 /* Open operation error                 */
#define OT_ERR_FSTOOL_READ_FAILURE             0x203 /* Read FATs informations error         */
#define OT_ERR_FSTOOL_WRITE_FAILURE            0x204 /* Update FATs informations error       */
#define OT_ERR_FSTOOL_NOT_ENOUGH_MEMORY        0x205 /* Not enough memory when fsck         */
#define OT_ERR_FSTOOL_FSTYPE_UNSUPPORT         0x206 /* File System type not support         */
#define OT_ERR_FSTOOL_FS_EXCEPTION             0x207 /* FS exception and cannot repair  */
#define OT_ERR_FSTOOL_FRAGMENT_SEVERELY        0x208 /* FATs Fragment severely               */
#define OT_ERR_FSTOOL_DEVICE_EXCEPTION         0x209 /* Device is exception so can not format a FAT32 file system */
#define OT_ERR_FSTOOL_SYSTEM_CALL_FAILURE      0x210 /* System call failure */
#define OT_ERR_FSTOOL_NOT_64K_CLUSTER          0x211 /* Cluster size is not 64K */

#define OT_DISK_LABEL_LEN 11

typedef enum {
    OT_FSTOOL_CHECK_MODE_ALWAYS = 0x00,  /* Check FS exception always */
    OT_FSTOOL_CHECK_MODE_DIRTY,          /* Check FS exception when FS is dirty */
    OT_FSTOOL_CHECK_MODE_ALWAYS_MAIN_FAT, /* Check FS exception on the basis of main fat always */
    OT_FSTOOL_CHECK_MODE_DIRTY_MAIN_FAT, /* Check FS exception on the basis of main fat when FS is dirty */
    OT_FSTOOL_CHECK_MODE_BUTT            /* others */
} OT_FSTOOL_CHECK_MODE_E;

typedef enum {
    OT_FSTOOL_FORMAT_MODE_ADVANCED = 0x00,  /* Advanced format */
    OT_FSTOOL_FORMAT_MODE_DISCARD,          /* Discard the partition and advanced format */
    OT_FSTOOL_FORMAT_MODE_BUTT             /* others */
} OT_FSTOOL_FORMAT_MODE_E;

typedef enum {
    OT_FSTOOL_LOG_LEVEL_DEBUG = 0,
    OT_FSTOOL_LOG_LEVEL_INFO,
    OT_FSTOOL_LOG_LEVEL_WARN,
    OT_FSTOOL_LOG_LEVEL_ERROR,
    OT_FSTOOL_LOG_LEVEL_FATAL,
    OT_FSTOOL_LOG_LEVEL_BUTT
} OT_FSTOOL_LOG_LEVEL_E;

/* allocates u32BufSize bytes memory */
typedef int (*OT_FSTOOL_BUF_ALLOC_FN)(unsigned long long *phyAddr, size_t bufSize, void **virAddr);

/* frees the memory space pointed to by pVmAddr */
typedef int (*OT_FSTOOL_BUF_FREE_FN)(unsigned long long *phyAddr, void *virAddr);

typedef struct {
    OT_FSTOOL_BUF_ALLOC_FN pfnBufAlloc;                        /* allocates u32BufSize bytes memory */
    OT_FSTOOL_BUF_FREE_FN  pfnBufFree;                         /* frees the memory space */
} OT_FSTOOL_BUF_OPS_S;

typedef struct {
    OT_FSTOOL_CHECK_MODE_E enMode;                        /* file system check mode */
    unsigned int u32FragmentThr;                         /* inverse proportion to the fragment  degree */
    unsigned int parts;                                  /* file system check number of gradation */
} OT_FSTOOL_CHECK_CFG_S;


typedef struct {
    OT_FSTOOL_FORMAT_MODE_E enMode;                        /* fscheck mode */
    unsigned int u32ClusterSize;                         /* cluster size,unit Byte */
    bool enable4KAlignCheck;                           /* 4K align check enable or disable flag */
    char diskLabel[OT_DISK_LABEL_LEN];                 /* disk volume label name */
    unsigned int parts;                                /* file system format number of gradation */
} OT_FSTOOL_FORMAT_CFG_S;

/**
 * @brief register buffer ops to module
 * @param[in]bufOps : buffer ops
 * on success, 0 is returned. On error, error code returned
*/
int SS_FSTOOL_RegisterBufOps(const OT_FSTOOL_BUF_OPS_S* bufOps);

/**
 * @brief unregister buffer ops
*/
void SS_FSTOOL_UnregisterBufOps(void);

/**
 * @brief set enabled log level, logs with equal or higher level than enabled will be output.
 *        The default level is OT_FSTOOL_LOG_LEVEL_ERROR.
 * @param[in]logLevel : enabled log level
 * on success, 0 is returned. On error, error code returned
*/
int SS_FSTOOL_SetLogLevel(OT_FSTOOL_LOG_LEVEL_E logLevel);

/**
 * @brief check the fsystem file.
 * @param[in]path : the path name for check
 * @param[in]checkCfg   : the point of file system check config.
 * on success, 0 is returned. On error, error code returned
*/
int SS_FSTOOL_Check(const char* path, const OT_FSTOOL_CHECK_CFG_S *checkCfg);

/**
 * @brief format the fsystem file.
 * @param[in]paszPath       : the path name of device
 * @param[in]formatCfg     : the point of format config.
 * on success, 0 is returned. On error, error code returned
*/
int SS_FSTOOL_Format(const char* path, const OT_FSTOOL_FORMAT_CFG_S *formatCfg);

#endif
