/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2025. All rights reserved.
 * Description: file manager common function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#include "filemng_common.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <dlfcn.h>
#ifndef __LITEOS__
#include <linux/msdos_fs.h>
#else
#include <fs/fs.h>
#endif
#ifdef CONFIG_RECORDMNG_TS
#include "ss_ts_demuxer.h"
#endif
#ifdef CONFIG_RECORDMNG_MP4
#include "ss_mp4_format.h"
#endif
#include "ss_appcomm_util.h"
#ifdef SUPPORT_FILE_MARKER
#include "filemng_marker.h"
#endif

#define FILEMNG_EXTENSION_LENGTH 4U

#if (defined(CONFIG_RECORDMNG_MP4) || defined(CONFIG_RECORDMNG_TS))
static td_s32 FILEMNG_GetFileSuffix(const td_char *filename, td_char *suffix, td_u32 suffixlen)
{
    const td_char *nameSuffix = strrchr(filename, '.');
    if (nameSuffix == TD_NULL) {
        MLOGE("input filename don't have . suffix \n");
        return OT_FILEMNG_EINVAL;
    }

    if ((strnlen(nameSuffix, FILEMNG_EXTENSION_LENGTH + 1) > FILEMNG_EXTENSION_LENGTH) ||
        (strnlen(nameSuffix, FILEMNG_EXTENSION_LENGTH) < 2)) { /* 2: minimum suffix length */
        MLOGE("input filename .suffix:%s  length too long, max len:%d \n", nameSuffix, FILEMNG_EXTENSION_LENGTH);
        return OT_FILEMNG_EINVAL;
    }

    snprintf_truncated_s(suffix, suffixlen, "%s", nameSuffix + 1);
    return TD_SUCCESS;
}
#endif

const td_char *FILEMNG_StrError(td_s32 errorCode)
{
    const td_char *errStr = TD_NULL;

    switch (errorCode) {
        case OT_FILEMNG_EINVAL:
            errStr = "Invalid argument";
            break;
        case OT_FILEMNG_ENOTINIT:
            errStr = "Not inited";
            break;
        case OT_FILEMNG_ELOST:
            errStr = "No such file";
            break;
        case OT_FILEMNG_ENOTREADY:
            errStr = "No such device or address";
            break;
        case OT_FILEMNG_EACCES:
            errStr = "Permission denied";
            break;
        case OT_FILEMNG_EEXIST:
            errStr = "File exists";
            break;
        case OT_FILEMNG_EFULL:
            errStr = "No space left on device";
            break;
        case OT_FILEMNG_EBUSY:
            errStr = "Operation now in progress";
            break;
        case OT_FILEMNG_ENORES:
            errStr = "Too many files,not enough filename";
            break;
        case OT_FILEMNG_EINTER:
            errStr = "Internal error";
            break;
        case OT_FILEMNG_ENOTMAIN:
            errStr = "Not Basic File";
            break;
        case OT_FILEMNG_EUNIDENTIFICATION:
            errStr = "Too many unrecognized files";
            break;
        case TD_SUCCESS:
            errStr = "Success";
            break;
        default:
            errStr = "Unknown error";
            break;
    }

    return errStr;
}

td_s32 FILEMNG_CheckPath(const td_char *mntPath, const td_char *rootDir)
{
    td_char rootPath[OT_APPCOMM_MAX_PATH_LEN];
    td_s32 ret = SS_PathIsDirectory(mntPath);
    if (ret != 1) {
        return OT_FILEMNG_ENOTREADY;
    }

    ret = sprintf_s(rootPath, OT_APPCOMM_MAX_PATH_LEN, "%s%s", mntPath, rootDir);
    if (ret <= 0) {
        MLOGE("sprintf %s and %s failed, ret:%d\n", mntPath, rootDir, ret);
        return OT_FILEMNG_EINTER;
    }
    ret = SS_PathIsDirectory((const td_char *)rootPath);
    if (ret == 1) {
        return TD_SUCCESS;
    } else if (ret == -1) {
        ret = SS_Mkdir((const td_char *)rootPath, S_IRWXU | S_IRWXG | S_IRWXO);
        if (ret != TD_SUCCESS) {
            return OT_FILEMNG_EACCES;
        }
    } else {
        return OT_FILEMNG_EEXIST;
    }

    return TD_SUCCESS;
}

#ifdef CONFIG_RECORDMNG_MP4
static td_bool FILEMNG_IsMP4(const td_char *filePath)
{
    td_char suffix[FILEMNG_EXTENSION_LENGTH] = {0};
    if (FILEMNG_GetFileSuffix((const td_char *)filePath, suffix, FILEMNG_EXTENSION_LENGTH) == TD_SUCCESS) {
        if ((strcasecmp(suffix, "MP4") == 0) || (strcasecmp(suffix, "LRV") == 0)) {
            return TD_TRUE;
        }
    }
    return TD_FALSE;
}

static td_s32 FILEMNG_GetMP4FileInfo(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo)
{
    if (FILEMNG_IsMP4(filePath)) {
        TD_MW_PTR handle;
        OT_MP4_CONFIG_S cfg = {0};
        snprintf_truncated_s(cfg.aszFileName, OT_MP4_MAX_FILE_NAME, "%s", filePath);
        cfg.enConfigType = OT_MP4_CONFIG_DEMUXER;

        if (SS_MP4_Create(&handle, &cfg) == TD_SUCCESS) {
            td_u64 duration = 0;
            SS_MP4_Destroy(handle, &duration);
            fileInfo->duration = (td_u32)duration;
        } else {
            MLOGE("get mp4 file info failed!\n");
            return TD_FAILURE;
        }
    }
    return TD_SUCCESS;
}
#endif

#ifdef CONFIG_RECORDMNG_TS
static td_bool FILEMNG_IsTS(const td_char *filePath)
{
    td_char suffix[FILEMNG_EXTENSION_LENGTH] = {0};
    if (FILEMNG_GetFileSuffix(filePath, suffix, FILEMNG_EXTENSION_LENGTH) == TD_SUCCESS) {
        if (strcasecmp(suffix, "TS") == 0) {
            return TD_TRUE;
        }
    }
    return TD_FALSE;
}

static td_s32 FILEMNG_GetTsFileInfo(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo)
{
    td_s32 ret;
    td_s64 duration;
    if (FILEMNG_IsTS(filePath)) {
        ret = SS_TS_DemuxerGetTsDuration(filePath, &duration);
        if (ret == TD_SUCCESS) {
            fileInfo->duration = duration;
        } else {
            MLOGE("get ts file info failed!\n");
            return TD_FAILURE;
        }
    }
    return TD_SUCCESS;
}
#endif

td_s32 FILEMNG_GetFileInfo(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo)
{
    struct stat fileStat;
#if (defined(CONFIG_RECORDMNG_MP4) || defined(CONFIG_RECORDMNG_TS))
    td_s32 ret;
#endif
    snprintf_truncated_s(fileInfo->absPath, OT_APPCOMM_MAX_PATH_LEN, "%s", filePath);
    if (stat(filePath, &fileStat) == 0) {
        fileInfo->fileSize = (td_u64)fileStat.st_size;
        struct tm time;
        localtime_r(&fileStat.st_mtime, &time);
        snprintf_truncated_s(fileInfo->createTime, OT_FILEMNG_MAX_DATETIME_LEN, "%04d/%02d/%02d %02d:%02d:%02d",
            time.tm_year + 1900, time.tm_mon + 1, time.tm_mday, /* 1900, start year */
            time.tm_hour, time.tm_min, time.tm_sec);
        fileInfo->duration = 0;
#ifdef CONFIG_RECORDMNG_MP4
        ret = FILEMNG_GetMP4FileInfo(filePath, fileInfo);
        if (ret != TD_SUCCESS) {
            MLOGE("get MP4 file info failed!\n");
            return ret;
        }
#endif
#ifdef CONFIG_RECORDMNG_TS
        ret = FILEMNG_GetTsFileInfo(filePath, fileInfo);
        if (ret != TD_SUCCESS) {
            MLOGE("get ts file info failed!\n");
            return ret;
        }
#endif
#ifdef SUPPORT_FILE_MARKER
        ret = FILEMNG_MARKER_GetFlag(filePath, &(fileInfo->flag));
        if (ret != TD_SUCCESS) {
            MLOGD("get file flag failed!\n");
        }
#endif
    } else {
        fileInfo->fileSize = 0;
        MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
        return OT_FILEMNG_ELOST;
    }

    return TD_SUCCESS;
}

td_s32 FILEMNG_HideFile(const td_char *filePath, td_bool hide)
{
    td_s32 ret;
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath(filePath, path, PATH_MAX, TD_TRUE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", filePath);
        return TD_FAILURE;
    }

#ifndef __LITEOS__
    td_s32 fd = open((const td_char *)path, O_RDWR);
    if (fd == -1) {
        MLOGE("open %s error:%d\n", path, errno);
        return TD_FAILURE;
    } else {
        td_u32 attr;
        ret = ioctl(fd, FAT_IOCTL_GET_ATTRIBUTES, &attr);
        if (ret == -1) {
            MLOGE("ioctl FAT_IOCTL_GET_ATTRIBUTES error:%d\n", errno);
        } else {
            if (hide == TD_TRUE) {
                attr |= ATTR_HIDDEN;
            } else {
                attr &= ~ATTR_HIDDEN;
            }
            ret = ioctl(fd, FAT_IOCTL_SET_ATTRIBUTES, &attr);
            if (ret == -1) {
                MLOGE("ioctl FAT_IOCTL_SET_ATTRIBUTES error:%d\n", errno);
            }
        }
        close(fd);
    }
#else
    if (hide == TD_TRUE) {
        ret = chattr(filePath, F_HID);
    } else {
        ret = chattr(filePath, 0);
    }
    if (ret != 0) {
        MLOGE("chattr error:%d\n", errno);
    }
#endif
    return ret;
}

td_s32 FILEMNG_HideDir(const td_char *dirPath, td_bool hide)
{
    td_s32 ret = TD_SUCCESS;
#ifndef __LITEOS__
    DIR *dp = opendir(dirPath);
    if (dp == NULL) {
        MLOGE("open %s error:%s\n", dirPath, strerror(errno));
        return TD_FAILURE;
    } else {
        td_u32 attr;
        td_s32 fd = dirfd(dp);
        ret = ioctl(fd, FAT_IOCTL_GET_ATTRIBUTES, &attr);
        if (ret == -1) {
            MLOGE("ioctl FAT_IOCTL_GET_ATTRIBUTES error:%s\n", strerror(errno));
        } else {
            if (hide == TD_TRUE) {
                attr |= ATTR_HIDDEN;
            } else {
                attr &= ~ATTR_HIDDEN;
            }
            ret = ioctl(fd, FAT_IOCTL_SET_ATTRIBUTES, &attr);
            if (ret == -1) {
                MLOGE("ioctl FAT_IOCTL_SET_ATTRIBUTES error:%s\n", strerror(errno));
            }
        }
        closedir(dp);
    }
#else
    if (hide == TD_TRUE) {
        ret = chattr(dirPath, F_HID);
    } else {
        ret = chattr(dirPath, 0);
    }
    if (ret != 0) {
        MLOGE("chattr error:%s\n", strerror(errno));
    }
#endif
    return ret;
}
