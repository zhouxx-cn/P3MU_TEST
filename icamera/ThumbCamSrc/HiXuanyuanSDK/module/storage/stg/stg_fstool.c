/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2026. All rights reserved.
 */
#include "stg_fstool.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <sys/mount.h>
#include <errno.h>
#include <limits.h>

#include "securec.h"
#include "ot_mw_type.h"
#include "ss_log.h"
#include "ot_defs.h"
#include "stg_common.h"
#include "stg_proc.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

#define STG_FSTOOL_FSTYPE_ID_OFFSET_EXFAT 3
#define STG_FSTOOL_FSTYPE_ID_LENGTH 8
#define STG_FSTOOL_FSTYPE_ID_EXFAT "EXFAT   "
#define STG_FSTOOL_FSTYPE_EXFAT "exfat"
#define STG_FSTOOL_FSTYPE_VFAT "vfat"
#define STG_FSTOOL_TEST_PARTITION_FILE_NAME "test.file"
#define STG_FSTOOL_TEST_PARTITION_DATA_LEN 4096
#define STG_FSTOOL_FAT_BOOT_SEC_LEN 512
#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
#define STG_FSTOOL_PARTITION_DETECT_CNT 100
#else
#define STG_FSTOOL_PARTITION_DETECT_CNT 20
#endif

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
#define STG_FSTOOL_PARTITION_DETECT_INTERVAL 100000
#else
#define STG_FSTOOL_PARTITION_DETECT_INTERVAL 10000
#endif

typedef struct {
    StgFsState fsState;
    TD_CHAR partionPath[OT_STORAGE_PATH_LEN_MAX];
    TD_CHAR mountPath[OT_STORAGE_PATH_LEN_MAX];
} StgFstoolCtx;

typedef struct FsToolNode {
    struct FsToolNode *next;
    OT_STORAGE_FS_TOOL_S tool;
} FsToolNode;

static FsToolNode *g_fsToolList = NULL;

static TD_S32 STG_FSTOOL_ReadPartition(const TD_CHAR *partionPath, off_t offset, size_t nmemb, TD_CHAR *fsType)
{
    TD_S32 ret = TD_SUCCESS;
    TD_CHAR realPath[PATH_MAX + 1] = { 0 };

    if (realpath(partionPath, realPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "real path(%s) failed, errno(%d)!\n", partionPath, errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    FILE *partionFile = fopen(realPath, "r");
    if (partionFile == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "open file(%s) failed errno(%d)!\n", realPath, errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    if ((fseeko(partionFile, offset, SEEK_SET) != 0) || (fread(fsType, 1, nmemb, partionFile) != nmemb)) {
        ret = OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
        OT_LOG_ERR(MODULE_STORAGE, "read file(%s) failed, errno(%d)!\n", realPath, errno);
    } else {
        fsType[nmemb] = '\0';
    }

    if (fclose(partionFile) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "close file(%s) failed, errno(%d)!\n", realPath, errno);
    }

    return ret;
}

static TD_S32 STG_FSTOOL_IsExFatType(const TD_CHAR *bootSector, TD_U32 bootSecLen)
{
    if (bootSecLen < (STG_FSTOOL_FSTYPE_ID_OFFSET_EXFAT + STG_FSTOOL_FSTYPE_ID_LENGTH)) {
        return TD_FAILURE;
    }
    if (strncmp(bootSector + STG_FSTOOL_FSTYPE_ID_OFFSET_EXFAT, STG_FSTOOL_FSTYPE_ID_EXFAT,
        STG_FSTOOL_FSTYPE_ID_LENGTH) == 0) {
        return TD_SUCCESS;
    }
    return TD_FAILURE;
}

static TD_S32 STG_FSTOOL_IsFat32Type(const TD_CHAR *bootSector, TD_U32 len)
{
    // if 1 condition of 2 is agree,then think it is fat32 system.
    TD_S32 ret = TD_SUCCESS;
    TD_U32 index;
    const TD_U32 fat32FileTypeOffeset = 82;
    const TD_U32 bsFileTypeSize = 8;
    if (len < STG_FSTOOL_FAT_BOOT_SEC_LEN) {
        OT_LOG_ERR(MODULE_STORAGE, "boot sector len is short\n");
        return TD_FAILURE;
    }
    // check BS_FilSysType equals "FAT32   ",if equals then return;
    const TD_CHAR bsFileSysType[] = { 0x46, 0x41, 0x54, 0x33, 0x32, 0x20, 0x20, 0x20 };
    for (index = 0; index < bsFileTypeSize; index++) {
        if (bsFileSysType[index] != bootSector[index + fat32FileTypeOffeset]) {
            break;
        }
    }
    if (index == bsFileTypeSize) {
        return TD_SUCCESS;
    }

    // accord to fat32 check bpb_bkbootsec and bpb reserved,if equal also judge fat32 system;
    const TD_U32 fat32BPBBkBootSec = 50;
    const TD_U32 bpbBkSize = 14;
    TD_CHAR fat32Identify[] = { 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    for (index = 0; index < bpbBkSize; index++) {
        if (fat32Identify[index] != bootSector[index + fat32BPBBkBootSec]) {
            ret = TD_FAILURE;
            break;
        }
    }
    return ret;
}

static TD_S32 STG_FSTOOL_GetFSType(const TD_CHAR *partionPath, TD_CHAR *fsType, TD_U32 typeLen)
{
    TD_CHAR bootSector[STG_FSTOOL_FAT_BOOT_SEC_LEN + 1] = { 0 };
    TD_S32 ret = STG_FSTOOL_ReadPartition(partionPath, 0, STG_FSTOOL_FAT_BOOT_SEC_LEN, bootSector);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "get fs type of partition(%s) failed!\n", partionPath);
        return ret;
    }

    ret = STG_FSTOOL_IsFat32Type(bootSector, STG_FSTOOL_FAT_BOOT_SEC_LEN + 1);
    if (ret == TD_SUCCESS) {
        ret = snprintf_s(fsType, typeLen, OT_STORAGE_PATH_LEN_MAX - 1, "%s", STG_FSTOOL_FSTYPE_VFAT);
        if (ret < 0) {
            OT_LOG_ERR(MODULE_STORAGE, "snprintf failed,and ret:%x!\n", ret);
            return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
        }
        return TD_SUCCESS;
    }

    ret = STG_FSTOOL_IsExFatType(bootSector, STG_FSTOOL_FAT_BOOT_SEC_LEN + 1);
    if (ret == TD_SUCCESS) {
        ret = snprintf_s(fsType, typeLen, OT_STORAGE_PATH_LEN_MAX - 1, "%s", STG_FSTOOL_FSTYPE_EXFAT);
        if (ret < 0) {
            OT_LOG_ERR(MODULE_STORAGE, "snprintf failed,and ret:%x!\n", ret);
            return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
        }
        return TD_SUCCESS;
    }

    // get type from other  file system support should add here,and fill fsType for mount and format ops.
    OT_LOG_ERR(MODULE_STORAGE, "unknow fs type of partition(%s)!\n", partionPath);
    return OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT;
}

static TD_S32 STG_FSTOOL_GetNode(const TD_CHAR *fsType, TD_U32 typeLen, FsToolNode **fsToolNode)
{
    FsToolNode *toolNode = g_fsToolList;

    while (toolNode != NULL) {
        if (strncmp(toolNode->tool.aszFSType, fsType, typeLen) == 0) {
            break;
        }

        toolNode = toolNode->next;
    }

    if (toolNode == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "no tool of fs(%s)!\n", fsType);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    *fsToolNode = toolNode;
    return TD_SUCCESS;
}

static TD_S32 STG_FSTOOL_CheckMMCBlkPath(const char *partionPath)
{
    TD_CHAR srcPath[PATH_MAX + 1] = { 0 };
    TD_CHAR blkPath[PATH_MAX + 1] = { 0 };
    TD_S32 ret;
    TD_U32 i;
    size_t partionLen = strlen(partionPath);
    for (i = 0; i < (partionLen - 1); i++) {
        // /dev/mmcblk0p1
        if ((*(partionPath + i) == 'p') && ((*(partionPath + i + 1) > '0') && (*(partionPath + i + 1) <= '9'))) {
            break;
        }
    }

    if ((i <= 0) || (i >= (partionLen - 1))) {
        OT_LOG_ERR(MODULE_STORAGE, "cannot parse blk path\n");
        return TD_FAILURE;
    }
    ret = strncpy_s(srcPath, PATH_MAX + 1, partionPath, i);
    if (ret != EOK) {
        OT_LOG_ERR(MODULE_STORAGE, "cpy blk path faild\n");
        return TD_FAILURE;
    }

    if (realpath(srcPath, blkPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "dev path (%s) is not exist\n", srcPath);
        return TD_FAILURE;
    }

    return ret;
}

static TD_S32 STG_FSTOOL_DetectPartition(const TD_CHAR *partionPath)
{
    TD_CHAR *realPathRet = NULL;
    TD_CHAR realPath[PATH_MAX + 1] = { 0 };
    TD_U32 detectCnt = 0;

    while (detectCnt < STG_FSTOOL_PARTITION_DETECT_CNT) {
        realPathRet = realpath(partionPath, realPath);
        if (realPathRet == NULL) {
            detectCnt++;
            ot_mw_usleep(STG_FSTOOL_PARTITION_DETECT_INTERVAL);
            continue;
        } else {
            break;
        }
    }
    if (realPathRet != NULL) {
        return TD_SUCCESS;
    }
    if (STG_FSTOOL_CheckMMCBlkPath(partionPath) == TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "dev block exist, partion %s not exist!\n", partionPath);
        return OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT;
    } else {
        OT_LOG_ERR(MODULE_STORAGE, "partion %s and dev block not exist!\n", partionPath);
        return OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
    }
}

static TD_S32 STG_FSTOOL_TestPartitionFile(const TD_CHAR *testFile, TD_U32 testFileLen, const TD_CHAR *testData,
    TD_U32 testDataLen, const TD_MW_PTR fsTool)
{
    TD_S32 ret = TD_SUCCESS;
    if ((testFileLen == 0) || (testDataLen == 0)) {
        OT_LOG_ERR(MODULE_STORAGE, "length is 0\n");
        return OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
    }
    TD_S32 fd = open(testFile, O_WRONLY | O_CREAT | O_TRUNC | O_SYNC, S_IRWXU);
    if (fd < 0) {
        (TD_VOID)STG_FSTOOL_Umount((TD_MW_PTR)fsTool, TD_FALSE);
        OT_LOG_ERR(MODULE_STORAGE, "open test file(%s) fail,errno(%d)\n", testFile, errno);
        return OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
    }

    if (write(fd, testData, testDataLen) < 0) {
        if (errno != ENOSPC) {
            OT_LOG_ERR(MODULE_STORAGE, "write test file fail, errno(%d)\n", errno);
            ret = OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
        } else {
            // space is full not return erron
            OT_LOG_WARN(MODULE_STORAGE, "test file fail, space full errno(%d)!\n", errno);
        }
    }

    if (close(fd) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "close file failure, errno(%d)\n", errno);
        ret = OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
    }

    if (remove(testFile) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "remove test file error, errno(%d)\n", errno);
        ret = OT_STORAGE_FSTOOL_ERR_DEVICE_EXCEPTION;
    }
    return ret;
}

static TD_S32 STG_FSTOOL_TestPartition(TD_MW_PTR fsTool, TD_MW_PTR storage)
{
    TD_CHAR testFile[PATH_MAX + 1] = { 0 };
    TD_CHAR testData[STG_FSTOOL_TEST_PARTITION_DATA_LEN] = { 0 };
    const StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    TD_S32 ret = memset_s(testData, STG_FSTOOL_TEST_PARTITION_DATA_LEN, 0x00, STG_FSTOOL_TEST_PARTITION_DATA_LEN);
    if (ret != EOK) {
        OT_LOG_ERR(MODULE_STORAGE, "testData memset_s failed! ret = 0x%x\n", ret);
        ret = OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE;
        return ret;
    }
    (TD_VOID)STG_FSTOOL_Umount(fsTool, TD_FALSE); // fault tolerant for fs has been mounted not by storage

    ret = STG_FSTOOL_Mount(fsTool, storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "mount exception, errno(%d) \n", errno);
        return ret;
    }
    TD_CHAR mountPath[PATH_MAX] = { 0 };
    if (realpath(fsToolCtx->mountPath, mountPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "mountPath is illegal(system errno %d)\n", errno);
        return OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE;
    }
    ret = snprintf_s(testFile, PATH_MAX + 1, PATH_MAX, "%s/%s", mountPath, STG_FSTOOL_TEST_PARTITION_FILE_NAME);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "aszTestFile snprintf_s failed!\n");
        return OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE;
    }
    ret = STG_FSTOOL_TestPartitionFile(testFile, PATH_MAX, testData, STG_FSTOOL_TEST_PARTITION_DATA_LEN, fsTool);
    (TD_VOID)STG_FSTOOL_Umount(fsTool, TD_FALSE); // resume unmount status
    return ret;
}

TD_S32 STG_FSTOOL_Register(const OT_STORAGE_FS_TOOL_S *fsToolCtx)
{
    FsToolNode *toolNode = g_fsToolList;
    if (fsToolCtx == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    while (toolNode != NULL) {
        if (strncmp(toolNode->tool.aszFSType, fsToolCtx->aszFSType, OT_STORAGE_PATH_LEN_MAX) == 0) {
            OT_LOG_ERR(MODULE_STORAGE, "tool of (%s) has registered!\n", fsToolCtx->aszFSType);
            return OT_ERR_STORAGE_ILLEGAL_PARAM;
        }

        toolNode = toolNode->next;
    }

    FsToolNode *curNode = (FsToolNode *)malloc(sizeof(FsToolNode));
    if (curNode == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "fstool node malloc failed!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = memset_s(curNode, sizeof(FsToolNode), 0x00, sizeof(FsToolNode));
    if (ret != EOK) {
        free(curNode);
        curNode = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    curNode->tool.pfnCheck = fsToolCtx->pfnCheck;
    curNode->tool.pfnFormat = fsToolCtx->pfnFormat;
    ret = snprintf_s(curNode->tool.aszFSType, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        fsToolCtx->aszFSType);
    if (ret < 0) {
        free(curNode);
        curNode = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    curNode->next = g_fsToolList;
    g_fsToolList = curNode;
    return TD_SUCCESS;
}

TD_S32 STG_FSTOOL_Unregister(const TD_CHAR *fsType)
{
    FsToolNode *toolNode = g_fsToolList;
    FsToolNode *prevNode = NULL;
    if (fsType == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    while (toolNode != NULL) {
        if (strncmp(toolNode->tool.aszFSType, fsType, OT_STORAGE_PATH_LEN_MAX) == 0) {
            break;
        }

        prevNode = toolNode;
        toolNode = toolNode->next;
    }

    if (toolNode == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "no tool of fs(%s)\n", fsType);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    if (prevNode == NULL) {
        g_fsToolList = g_fsToolList->next;
    } else {
        prevNode->next = toolNode->next;
    }

    free(toolNode);
    toolNode = NULL;
    return TD_SUCCESS;
}

TD_S32 STG_FSTOOL_Create(const StgFstoolCfg *fsToolCfg, TD_MW_PTR *fsTool)
{
    if ((fsTool == NULL) || (fsToolCfg == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    StgFstoolCtx *toolCtx = (StgFstoolCtx *)malloc(sizeof(StgFstoolCtx));
    if (toolCtx == NULL) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = memset_s(toolCtx, sizeof(StgFstoolCtx), 0x00, sizeof(StgFstoolCtx));
    if (ret != EOK) {
        free(toolCtx);
        toolCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    toolCtx->fsState = STG_FS_STATE_IDEL;
    ret = snprintf_s(toolCtx->partionPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        fsToolCfg->partitionPath);
    if (ret < 0) {
        free(toolCtx);
        toolCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    ret = snprintf_s(toolCtx->mountPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        fsToolCfg->mountPath);
    if (ret < 0) {
        free(toolCtx);
        toolCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    *fsTool = toolCtx;
    return TD_SUCCESS;
}

TD_VOID STG_FSTOOL_Destroy(TD_MW_PTR fsTool)
{
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    free(fsToolCtx);
}

TD_VOID STG_FSTOOL_SetState(TD_MW_PTR fsTool, StgFsState fsState)
{
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    fsToolCtx->fsState = fsState;
    return;
}

TD_VOID STG_FSTOOL_GetState(const TD_MW_PTR fsTool, StgFsState *fsState)
{
    const StgFstoolCtx *fsToolCtx = (const StgFstoolCtx *)fsTool;
    if ((fsToolCtx == NULL) || (fsState == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "fstool or fsstate is null\n");
        return;
    }
    *fsState = fsToolCtx->fsState;
    return;
}

TD_S32 STG_FSTOOL_GetPartitionPath(TD_MW_PTR fsTool, TD_CHAR *path, TD_U32 pathLen)
{
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    if ((fsToolCtx == NULL) || (path == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "%s  %d  null pointer err\n", __FUNCTION__, __LINE__);
        return OT_ERR_STORAGE_NULL_PTR;
    }
    TD_S32 ret = snprintf_s(path, pathLen, OT_STORAGE_PATH_LEN_MAX - 1, "%s", fsToolCtx->partionPath);
    if (ret < 0) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    return TD_SUCCESS;
}

TD_S32 STG_FSTOOL_GetInfo(TD_MW_PTR fsTool, OT_STORAGE_FS_INFO_S *fsInfo)
{
    struct statfs stFSbuf = { 0 };
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    if ((fsToolCtx == NULL) || (fsInfo == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    if (statfs(fsToolCtx->mountPath, &stFSbuf) != TD_SUCCESS) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    fsInfo->u64ClusterSize = (TD_U64)stFSbuf.f_bsize;
    if (((stFSbuf.f_blocks != 0) && ((TD_U64)stFSbuf.f_bsize >= (ULLONG_MAX / stFSbuf.f_blocks))) ||
        ((stFSbuf.f_bavail != 0) && ((TD_U64)stFSbuf.f_bsize >= (ULLONG_MAX / stFSbuf.f_bavail)))) {
        OT_LOG_ERR(MODULE_STORAGE, "multiplier over flow!\n");
        return OT_ERR_STORAGE_DEV_ERROR;
    }
    fsInfo->u64TotalSize = (TD_U64)stFSbuf.f_bsize * stFSbuf.f_blocks;
    fsInfo->u64AvailableSize = (TD_U64)stFSbuf.f_bsize * stFSbuf.f_bavail;
    fsInfo->u64UsedSize = (TD_U64)(fsInfo->u64TotalSize - fsInfo->u64AvailableSize);
    return TD_SUCCESS;
}

OT_STORAGE_FSTOOL_ERR_E STG_FSTOOL_Check(TD_MW_PTR fsTool, TD_MW_PTR storage)
{
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    FsToolNode *toolNode = NULL;
    TD_CHAR fsType[OT_STORAGE_PATH_LEN_MAX] = { 0 };

    if (fsTool == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "%s  %d  null pointer err\n", __FUNCTION__, __LINE__);
        return OT_ERR_STORAGE_NULL_PTR;
    }
    TD_S32 ret = STG_FSTOOL_DetectPartition(fsToolCtx->partionPath);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "do fsck(%s) failed.\n", fsToolCtx->partionPath);
        return (OT_STORAGE_FSTOOL_ERR_E)ret;
    }

    ret = STG_FSTOOL_GetFSType(fsToolCtx->partionPath, fsType, OT_STORAGE_PATH_LEN_MAX);
    if (ret != TD_SUCCESS) {
        if (ret == OT_ERR_STORAGE_SYSTEM_CALL_FAILURE) {
            ret = OT_STORAGE_FSTOOL_ERR_READ_FAIL;
        } else {
            ret = OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT;
        }
        OT_LOG_ERR(MODULE_STORAGE, "do fsck(%s) failed!\n", fsToolCtx->partionPath);
        return (OT_STORAGE_FSTOOL_ERR_E)ret;
    }

    if (STG_FSTOOL_GetNode(fsType, OT_STORAGE_PATH_LEN_MAX, &toolNode) != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "do fsck(%s) failed!\n", fsToolCtx->partionPath);
        return OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT;
    }

    ret = STG_FSTOOL_TestPartition(fsTool, storage);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "test partition(%s) failed!\n", fsToolCtx->partionPath);
        return ret;
    }

    return toolNode->tool.pfnCheck(fsToolCtx->partionPath);
}

TD_S32 STG_FSTOOL_Format(const TD_MW_PTR fsTool, const TD_CHAR *fsType, TD_U64 clusterSize)
{
    const StgFstoolCtx *fsToolCtx = (const StgFstoolCtx *)fsTool;
    FsToolNode *toolNode = NULL;

    if (fsType == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "%s  %d  null pointer err\n", __FUNCTION__, __LINE__);
        return OT_ERR_STORAGE_NULL_PTR;
    }
    if (STG_FSTOOL_GetNode(fsType, OT_STORAGE_PATH_LEN_MAX, &toolNode) != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "not support format(%s)!\n", fsType);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    return toolNode->tool.pfnFormat(fsToolCtx->partionPath, clusterSize);
}

/* storage is used to refresh proc */
TD_S32 STG_FSTOOL_Mount(TD_MW_PTR fsTool, TD_MW_PTR storage)
{
    if (fsTool == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }

    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    FsToolNode *toolNode = NULL;
    TD_CHAR fsType[OT_STORAGE_PATH_LEN_MAX] = { 0 };

    TD_S32 ret = STG_FSTOOL_GetFSType(fsToolCtx->partionPath, fsType, OT_STORAGE_PATH_LEN_MAX);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "do mount(%s) failed!\n", fsToolCtx->partionPath);
        return OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE;
    }

    if (STG_FSTOOL_GetNode(fsType, OT_STORAGE_PATH_LEN_MAX, &toolNode) != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "do mount(%s) failed!\n", fsToolCtx->partionPath);
        return OT_STORAGE_FSTOOL_ERR_FSTYPE_UNSUPPORT;
    }

    STG_PROC_SetStartTime(storage, STG_PROC_DURATION_TYPE_MOUNT);
    ret = mount(fsToolCtx->partionPath, fsToolCtx->mountPath, fsType, MS_NOEXEC | MS_NOATIME | MS_NODIRATIME, 0);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "mount %s on %s failure, errno(%d)!\n",
            fsToolCtx->partionPath, fsToolCtx->mountPath, errno);
        return OT_STORAGE_FSTOOL_ERR_SYSTEM_CALL_FAILURE;
    }
    STG_PROC_RefDuration(storage, STG_PROC_DURATION_TYPE_MOUNT);

    return TD_SUCCESS;
}

TD_S32 STG_FSTOOL_Umount(const TD_MW_PTR fsTool, TD_BOOL enableLog)
{
    StgFstoolCtx *fsToolCtx = (StgFstoolCtx *)fsTool;
    if (umount(fsToolCtx->mountPath) != TD_SUCCESS) {
        if (enableLog) {
            OT_LOG_ERR(MODULE_STORAGE, "umount %s failure, errno(%d)!\n",
                fsToolCtx->mountPath, errno);
        }
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    return TD_SUCCESS;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
