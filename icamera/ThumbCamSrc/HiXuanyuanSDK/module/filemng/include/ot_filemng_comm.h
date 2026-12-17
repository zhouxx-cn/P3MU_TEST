/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: define file manager comm struct
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef OT_FILEMNG_COMM_H
#define OT_FILEMNG_COMM_H

#include "ot_appcomm_ref_define.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* macro define */
#define OT_FILEMNG_MAX_DATETIME_LEN 20  /* max date time string length */
#define OT_FILEMNG_MAX_FILECNT_IN_OBJ 6 /* max file count in one file object */

/* error code define */
#define OT_FILEMNG_EINVAL OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EINVAL)                  /* Invalid argument */
#define OT_FILEMNG_ENOTINIT OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ENOINIT)               /* Not inited */
#define OT_FILEMNG_ELOST OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ELOST)                    /* No such file */
#define OT_FILEMNG_ENOTREADY OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ENOTREADY)            /* No such device or address */
#define OT_FILEMNG_EACCES OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EACCES)                  /* Permission denied */
#define OT_FILEMNG_EEXIST OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EEXIST)                  /* File exists */
#define OT_FILEMNG_EFULL OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EFULL)                    /* No space left on device */
#define OT_FILEMNG_EBUSY OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EBUSY)                    /* Operation now in progress */
#define OT_FILEMNG_ENORES OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ENORES)                  /* Not enough filename */
#define OT_FILEMNG_EINTER OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_EINTER)                  /* Internal error */
#define OT_FILEMNG_ENOTMAIN OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ERRNO_CUSTOM_BASE + 1) /* Not Basic File */
#define OT_FILEMNG_EUNIDENTIFICATION OT_REF_ERR_ID(OT_REF_MOD_FILEMNG, OT_ERRNO_CUSTOM_BASE + 2) /* Unrecognized file */

/* struct define */
/* define media operating function struct of record manager */
typedef struct {
    td_s32 (*addRepairFileName)(const td_char *filePath, td_void *argv);
    td_s32 (*getRepairFileName)(td_u32 fileIndex, td_char *filePath, td_u32 maxFilePathLen, td_void *argv);
    td_s32 (*getRepairFileCnt)(td_u32 *repairFileListCnt, td_void *argv);
    td_void *argv;
} OT_FILEMNG_RepairOperation;

/* file repair configuration */
typedef struct {
    td_bool enable;           /* file repair enable or not */
    td_bool isParseExtraMdat; /* parse extra Mdat or not */
#ifdef SUPPORT_CUSTOM_BACKUP_FILE
    OT_FILEMNG_RepairOperation operation; /* Add/Get repair name callback */
#else
    td_char rootPath[OT_APPCOMM_MAX_PATH_LEN];   /* file repair root path. eg."/app/private/" */
    td_char topDirName[OT_APPCOMM_MAX_PATH_LEN]; /* file repair top directory name in root path. eg."DCIM" */
#endif
} OT_FILEMNG_RepairCfg;

/* file type */
typedef enum {
    OT_FILEMNG_FILE_TYPE_RECORD = 0, /* record file. eg. *.MP4,*.LRV,*.MOV,etc */
    OT_FILEMNG_FILE_TYPE_PHOTO,      /* photo file. eg. *.JPG,*.DNG,etc */
    OT_FILEMNG_FILE_TYPE_BUTT
} OT_FILEMNG_FileType;

/* file information */
typedef struct {
    td_char absPath[OT_APPCOMM_MAX_PATH_LEN];        /* file name ,eg. "/app/sd/SSCAM/Photo/2017_05_27_11281500.JPG" */
    td_char createTime[OT_FILEMNG_MAX_DATETIME_LEN]; /* file create time ,eg."2017/05/27 11:28:15" */
    td_u64 fileSize;                                 /* file size in bytes. eg. 120,100,100 */
    td_u32 duration;                                 /* record file duration in seconds. eg. 300 */
#ifdef SUPPORT_FILE_MARKER
    td_u8 flag; /**<mark flag. 0 means no mark */
#endif
} OT_FILEMNG_FileInfo;

/* file name list in file object */
typedef struct {
    td_u8 fileCnt;                                                            /* file count in the file object */
    td_char filename[OT_FILEMNG_MAX_FILECNT_IN_OBJ][OT_APPCOMM_MAX_PATH_LEN]; /* file name list in the file object */
} OT_FILEMNG_FileObjNames;

/* file object information */
typedef struct {
    OT_FILEMNG_FileInfo basicFile;     /* basic file information */
    OT_FILEMNG_FileObjNames fileNames; /* file name list in the file object */
} OT_FILEMNG_FileObj;

/* file manager configuration */
typedef struct {
    td_char mntPath[OT_APPCOMM_MAX_PATH_LEN]; /* disk mount path. eg."/app/sd/" */
    OT_FILEMNG_RepairCfg repairCfg;           /* file repair configuration */
} OT_FILEMNG_CommCfg;

/* event ID define */
typedef enum {
    OT_EVENT_FILEMNG_SCAN_COMPLETED = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 0),
    OT_EVENT_FILEMNG_SCAN_FAIL = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 1),
    OT_EVENT_FILEMNG_SPACE_FULL = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 2),
    OT_EVENT_FILEMNG_SPACE_ENOUGH = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 3),
    OT_EVENT_FILEMNG_REPAIR_BEGIN = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 4),
    OT_EVENT_FILEMNG_REPAIR_END = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 5),
    OT_EVENT_FILEMNG_REPAIR_FAILED = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 6),
    OT_EVENT_FILEMNG_UNIDENTIFICATION = OT_REF_EVENT_ID(OT_REF_MOD_FILEMNG, 7),
    OT_EVENT_FILEMNG_BUTT
} OT_EVENT_Filemng;

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of OT_FILEMNG_COMM_H */
