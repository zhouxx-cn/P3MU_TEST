/*
 * Copyright (c) 2020 Shenshu Technologies CO., LIMITED.
 */

#ifndef OT_STORAGE_H
#define OT_STORAGE_H
#include "ot_mw_type.h"
#include "ot_error_def.h"
#include "ot_defs.h"
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/** \addtogroup     STORAGE */
/** @{ */ /** <!-- [STORAGE] */
typedef enum {
    APP_STORAGE_ERR_SYSTEM_CALL_FAILURE = 0x40,
    APP_STORAGE_ERR_NULL_PTR = 0x41,

    APP_STORAGE_ERR_ILLEGAL_PARAM = 0x50,
    APP_STORAGE_ERR_INVALID_HANDLE = 0x51,
    APP_STORAGE_ERR_INST_CNT_UPPER_LIMIT = 0x52,

    APP_STORAGE_ERR_DEV_DISCONNECT = 0x60,
    APP_STORAGE_ERR_DEV_ERROR = 0x61,

    APP_STORAGE_ERR_FS_CHECKING = 0x70,
    APP_STORAGE_ERR_FS_EXCEPTION = 0x71,
    APP_STORAGE_ERR_FS_NOT_MOUNTED = 0x72,

    APP_STORAGE_ERR_RUNNING = 0x80,
    APP_STORAGE_ERR_PAUSED = 0x81,

    APP_STORAGE_ERR_BUTT = 0xFF
} OT_APP_STORAGE_ERR_CODE_E;

#define OT_ERR_STORAGE_SYSTEM_CALL_FAILURE \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_SYSTEM_CALL_FAILURE)
#define OT_ERR_STORAGE_NULL_PTR \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_NULL_PTR)
#define OT_ERR_STORAGE_ILLEGAL_PARAM \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_ILLEGAL_PARAM)
#define OT_ERR_STORAGE_INVALID_HANDLE \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_INVALID_HANDLE)
#define OT_ERR_STORAGE_INST_CNT_UPPER_LIMIT \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_INST_CNT_UPPER_LIMIT)
#define OT_ERR_STORAGE_DEV_DISCONNECT \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_DEV_DISCONNECT)
#define OT_ERR_STORAGE_DEV_ERROR      OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_DEV_ERROR)

#define OT_ERR_STORAGE_FS_CHECKING    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_FS_CHECKING)
#define OT_ERR_STORAGE_FS_EXCEPTION \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_FS_EXCEPTION)
#define OT_ERR_STORAGE_FS_NOT_MOUNTED \
    OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_FS_NOT_MOUNTED)

#define OT_ERR_STORAGE_RUNNING OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_RUNNING)
#define OT_ERR_STORAGE_PAUSED  OT_APP_DEF_ERR(OT_APPID_STORAGE, APP_ERR_LEVEL_ERROR, APP_STORAGE_ERR_PAUSED)

#define OT_STORAGE_PATH_LEN_MAX 256
#define OT_STORAGE_INST_CNT_MAX 2

/** storage instance configuration */
typedef struct {
    TD_U8 u8DevPortNo;                                 /* device port number, 0 identifying host port MCI0 */
    TD_U8 u8DevErrCountThr;                            /* device error count threshold, exceed means broken */
    TD_CHAR aszPartitionPath[OT_STORAGE_PATH_LEN_MAX]; /* storage partition path */
    TD_CHAR aszMountPath[OT_STORAGE_PATH_LEN_MAX];     /* storage mounted path */
} OT_STORAGE_CFG_S;

/** storage instance state enum */
typedef enum {
    OT_STORAGE_STATE_DEV_UNPLUGGED = 0x00, /* device already plugout */
    OT_STORAGE_STATE_DEV_CONNECTING,       /* device connecting */
    OT_STORAGE_STATE_DEV_CONNECT_FAILED,  /* sd card connect failed */
    OT_STORAGE_STATE_DEV_ERROR,            /* sd card error */
    OT_STORAGE_STATE_FS_CHECKING,          /* device doing fscheck */
    OT_STORAGE_STATE_FS_CHECK_FAILED,      /* device fscheck failed */
    OT_STORAGE_STATE_FS_EXCEPTION,         /* device file system exception */
    OT_STORAGE_STATE_MOUNTED,              /* device mounted */
    OT_STORAGE_STATE_MOUNT_FAILED,         /* device mount fail */
    OT_STORAGE_STATE_IDLE                  /* init state */
} OT_STORAGE_STATE_E;

/** storage device transmission speed enum */
typedef enum {
    OT_STORAGE_TRANSMISSION_SPEED_1_4M = 0x00, /* device transfer speed above 1-4  MB/s */
    OT_STORAGE_TRANSMISSION_SPEED_4_10M,       /* device transfer speed above 4-10 MB/s */
    OT_STORAGE_TRANSMISSION_SPEED_10_30M,      /* device transfer speed above 10-30 MB/s */
    OT_STORAGE_TRANSMISSION_SPEED_30_50M,      /* device transfer speed above 30-50 MB/s */
    OT_STORAGE_TRANSMISSION_SPEED_50_100M,     /* device transfer speed above 50-100MB/s */
    OT_STORAGE_TRANSMISSION_SPEED_EXCEED_100M, /* device transfer speed above 100MB/s and faster */
    OT_STORAGE_TRANSMISSION_SPEED_BUTT         /* others */
} OT_STORAGE_TRANSMISSION_SPEED_E;

typedef struct {
    TD_CHAR aszDevType[OT_STORAGE_PATH_LEN_MAX];   /* device type,such as SD or MMC */
    TD_CHAR aszCID[OT_STORAGE_PATH_LEN_MAX];       /* device id info */
    TD_CHAR aszWorkMode[OT_STORAGE_PATH_LEN_MAX];  /* device work mode */
    TD_CHAR aszWorkClock[OT_STORAGE_PATH_LEN_MAX]; /* device actual work clock */
    OT_STORAGE_TRANSMISSION_SPEED_E enTranSpeed;   /* device transmission rate info */
} OT_STORAGE_DEV_INFO_S;

/* storage file system  information */
typedef struct {
    TD_U64 u64ClusterSize;   /* DEV partition cluster size(unit bytes) */
    TD_U64 u64TotalSize;     /* DEV partition total space size(unit bytes) */
    TD_U64 u64AvailableSize; /* DEV partition free space size(unit bytes) */
    TD_U64 u64UsedSize;      /* DEV partition used space size(unit bytes) */
} OT_STORAGE_FS_INFO_S;

// errorcode should accord with fstool.
typedef enum {
    OT_STORAGE_FSTOOL_SUCCESS = 0x00,                  /* success                           */
    OT_STORAGE_FSTOOL_ERR_ILLEGAL_PARAM = 0x201,       /* Illegal param                     */
    OT_STORAGE_FSTOOL_ERR_OPEN_FAIL = 0x202,           /* Open operation error              */
    OT_STORAGE_FSTOOL_ERR_READ_FAIL = 0x203,           /* Read FATs informations error      */
    OT_STORAGE_FSTOOL_ERR_WRITE_FAIL = 0x204,          /* Update FATs informations error    */
    OT_STORAGE_FSTOOL_ERR_NOT_ENOUGH_MEMORY = 0x205,   /* Not enough memory when fsck       */
    OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT = 0x206,    /* Fs type unsupport                 */
    OT_STORAGE_FSTOOL_ERR_FS_EXCEPTION = 0x207,        /* FS exception and cannot repair    */
    OT_STORAGE_FSTOOL_ERR_FRAGMENT_SEVERELY = 0x208,   /* FATs Fragment severely            */
    OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION = 0x209,    /* Device is exception or broken     */
    OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE = 0x210, /* System call failure               */
    OT_STORAGE_FSTOOL_ERR_FS_NOT_64K_CLUSTER = 0x211,  /* Cluster size is not 64K           */
    OT_STORAGE_FSTOOL_ERR_ERR_BUTT
} OT_STORAGE_FSTOOL_ERR_E;

typedef struct {
    OT_STORAGE_FSTOOL_ERR_E(*pfnCheck)(const TD_CHAR *partitionPath);
    OT_STORAGE_FSTOOL_ERR_E(*pfnFormat)(const TD_CHAR *partitionPath, TD_U64 clusterSize);
    TD_CHAR aszFSType[OT_STORAGE_PATH_LEN_MAX];
} OT_STORAGE_FS_TOOL_S;

typedef TD_VOID (*OT_STORAGE_ON_STATE_CHANGE_PFN)(TD_MW_PTR storage, const TD_CHAR *partitionPath,
    OT_STORAGE_STATE_E state, TD_S32 errCode);

/**
*   @brief  register fstool(fscheck & fsformat) to storage.
*   @user should register at least one filesystem type(such as vfat) fstool before create storage.
*   @param[in] fsTool : OT_STORAGE_FS_TOOL_S*: fstool
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_RegisterFSTool(const OT_STORAGE_FS_TOOL_S *fsTool);

/**
*   @brief  unregister FSTool(FSCheck & FSFormat) to storage.
*   @user should unregister fstools after destroy all storage intance.
*   @param[in] fsType : TD_CHAR*: filesystem type of fstool
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_UnregisterFSTool(const TD_CHAR *fsType);

/**
*   @brief  create a storage intance.
*   @param[in] stgCfg : OT_STORAGE_CFG_S*: configuration of storage intance
*   @param[in] onStateChange : OT_STORAGE_ON_STATE_CHANGE_PFN: storage state change callback func
*   @param[out] storage : TD_MW_PTR*: point to the handler of new storage intance
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_Create(const OT_STORAGE_CFG_S *stgCfg, const OT_STORAGE_ON_STATE_CHANGE_PFN onStateChange,
                         TD_MW_PTR *storage);

/**
*   @brief  destroy a storage intance.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_Destroy(TD_MW_PTR storage);

/**
*   @brief  get state of storage intance specified with storage.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @param[out] state : OT_STORAGE_STATE_E*: the storage intance state
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_GetState(TD_MW_PTR storage, OT_STORAGE_STATE_E *state);

/**
*   @brief  get file system info of storage intance specified with storage.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @param[out] fsInfo : OT_STORAGE_FS_INFO_S*: the storage intance file system info
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_GetFSInfo(TD_MW_PTR storage, OT_STORAGE_FS_INFO_S *fsInfo);

/**
*   @brief  get device info of storage intance specified with storage.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @param[out] devInfo : OT_STORAGE_DEV_INFO_S*: the storage intance device info
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_GetDevInfo(TD_MW_PTR storage, OT_STORAGE_DEV_INFO_S *devInfo);

/**
*   @brief format a new file system on the device(partition) of storage intance.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @param[in] fsType : TD_CHAR*: file system type
*   @param[in] clusterSize : TD_U64: file system cluster size
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_Format(TD_MW_PTR storage, const TD_CHAR *fsType, TD_U64 clusterSize);

/**
*   @brief  pause storage intance. if paused, the storage intance will not monitor and
*   notify the device state change.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_Pause(TD_MW_PTR storage);

/**
*   @brief  resume storage intance. the paused storage intance will monitor and
*    notify the device state change after resumed.
*   @param[in] storage : TD_MW_PTR: handler of the storage intance
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_STORAGE_Resume(TD_MW_PTR storage);

/** @} */ /** <!-- ==== STORAGE End ==== */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */
#endif /* End of #ifndef OT_STORAGE_H */
