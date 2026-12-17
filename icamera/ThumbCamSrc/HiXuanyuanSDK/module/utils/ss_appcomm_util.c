/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: common utils functions.
 * Author: Software Develop Team
 * Create: 2017-12-18
 */
#include "ss_appcomm_util.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <securec.h>


static td_s32 CheckStringAscii(const td_char *data)
{
    const td_char *point = data;
    while (*point != '\0') {
        if (*(point) < 0) {
            return TD_FAILURE;
        }
        point++;
    }
    return TD_SUCCESS;
}

/* Check escape characters and: characters. */
static td_s32 CheckEscapeCharacter(const td_char *data)
{
    const td_char *point = data;
    if (CheckStringAscii(data) != TD_SUCCESS) {
        return TD_FAILURE;
    }
    const td_char avoid[] = { '\\', ':', '*', '?', '"', '<', '>', '|' };
    while (*point != '\0') {
        if (*point <= ' ') {
            return TD_FAILURE;
        }
        for (td_u32 i = 0; i < ARRAY_SIZE(avoid); i++) {
            if (*point == avoid[i]) {
                return TD_FAILURE;
            }
        }
        point++;
    }
    return TD_SUCCESS;
}

#define OFFSET_BYTE_1 1
#define OFFSET_BYTE_2 2
#define OFFSET_BYTE_3 3
/* Check escape characters and special characters such as. /: in strings. */
static td_s32 CheckValidCharacters(const td_char *data)
{
    const td_char *point = data;
    if (CheckStringAscii(data) != TD_SUCCESS) {
        return TD_FAILURE;
    }
    while (*point != '\0') {
        /* Escape characters and: are not allowed. < = > ? Special characters such as. */
        if (((*point > 0x20 && *point <= 0x3a) || (*point > 0x3f && *point <= 0x7e))) {
            /* Exclusions .0 ..0 ./0 ../0 */
            if ((*point == 0x2e && *(point + OFFSET_BYTE_1) == '\0') || (*point == 0x2e &&
                *(point + OFFSET_BYTE_1) == 0x2e && *(point + OFFSET_BYTE_2) == '\0') ||
                (*point == 0x2e && *(point + OFFSET_BYTE_1) == 0x2f && *(point + OFFSET_BYTE_2) == '\0') ||
                (*point == 0x2e && *(point + OFFSET_BYTE_1) == 0x2e && *(point + OFFSET_BYTE_2) == 0x2f &&
                *(point + OFFSET_BYTE_3) == '\0')) {
                return TD_FAILURE;
            }
            point++;
        } else {
            return TD_FAILURE;
        }
    }
    return TD_SUCCESS;
}

td_char *SS_RealPath(const td_char *inputPath, td_char *resolvedPath, td_u32 resolvedPathSize, td_bool fileExist)
{
    if ((inputPath == TD_NULL) || (resolvedPath == TD_NULL)) {
        return TD_NULL;
    }
    if ((strnlen(inputPath, PATH_MAX) >= PATH_MAX) || (resolvedPathSize < PATH_MAX)) {
        MLOGD("The path length is abnormal.\n");
        return TD_NULL;
    }
    if (CheckEscapeCharacter(inputPath) != TD_SUCCESS) {
        MLOGD("The path name contains invalid characters.\n");
        return TD_NULL;
    }
    if (fileExist == TD_TRUE) {
        return realpath(inputPath, resolvedPath);
    }
    /* Standardize the file path before the slash '/' */
    td_char *slash = strrchr(inputPath, '/');
    if (slash == TD_NULL) {
        return TD_NULL;
    }
    td_char path[PATH_MAX] = {0};
    size_t len = slash - inputPath + 1;
    if (len > PATH_MAX) {
        return TD_NULL;
    }
    errno_t ret = strncpy_s(path, len, inputPath, len - 1);
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE(ret == EOK, TD_NULL, "strncpy_s");
    td_char standardPath[PATH_MAX] = {0};
    if (realpath(path, standardPath) == TD_NULL) {
        return TD_NULL;
    }
    /* Combine the standardized path with the file name */
    (td_void)snprintf_truncated_s(resolvedPath, resolvedPathSize, "%s/%s", standardPath, slash);
    return resolvedPath;
}

td_s32 SS_PathIsDirectory(const td_char *path)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(path, TD_FAILURE);
    size_t len = strnlen(path, OT_APPCOMM_MAX_PATH_LEN);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(len > 0 && len < OT_APPCOMM_MAX_PATH_LEN, TD_FAILURE);
    struct stat statBuf;
    td_s32 ret = stat(path, &statBuf);
    if (ret == 0) {
        if ((statBuf.st_mode & S_IFDIR) > 0) {
            return 1; /* 1: is dir */
        } else {
            return 0; /* 0: is file */
        }
    }
    return TD_FAILURE;
}
/*
    If the number of slashes (/) in a character string is greater than 8, an error is returned.
*/
#define MAXIMUM_PATH_DEPTH 8
static td_s32 RootCharCount(const td_char *path)
{
    const td_char *pathPointer = path;
    td_u32 i = 0;

    while (*pathPointer != '\0') {
        if (*pathPointer == '/') {
            i++;
        }
        if (i > MAXIMUM_PATH_DEPTH) {
            return TD_FAILURE;
        }
        pathPointer++;
    }
    return TD_SUCCESS;
}

static td_s32 PathValidityCheck(const td_char *path)
{
    if (CheckValidCharacters(path) != TD_SUCCESS) {
        MLOGE("Failed to CheckValidCharacters %s\n", path);
        return TD_FAILURE;
    }
    if (strncmp(path, "/", 2) == 0) { /* 2:max strlen */
        return TD_FAILURE;
    }
    if (RootCharCount(path) == TD_FAILURE) {
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

td_s32 SS_Rmdir(const td_char *path)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(path, TD_FAILURE);

    if (PathValidityCheck(path) == TD_FAILURE) {
        return TD_FAILURE;
    }
    DIR *dir = opendir(path);
    if (dir == TD_NULL) {
        MLOGE("opendir[%s] failed\n", path);
        return TD_FAILURE;
    }
    while (1) {
        struct dirent *dirent = readdir(dir);
        if (dirent == TD_NULL) {
            break;
        }

        if ((strncmp(dirent->d_name, ".", 2) == 0) || (strncmp(dirent->d_name, "..", 3) == 0)) { /* 2,3 string length */
            continue;
        }
        td_char subDir[OT_APPCOMM_MAX_PATH_LEN];
        (td_void)snprintf_truncated_s(subDir, sizeof(subDir), "%s/%s", path, dirent->d_name);
        td_s32 ret = SS_PathIsDirectory((const td_char *)subDir);
        if (ret == 1) {
            ret = SS_Rmdir((const td_char *)subDir);
            if (ret != TD_SUCCESS) {
                MLOGD("Delete SubDir[%s] failed\n", subDir);
                closedir(dir);
                return TD_FAILURE;
            }
        } else if (ret == 0) {
            (td_void)remove(subDir);
        }
    }
    closedir(dir);
    (td_void)remove(path);
    return TD_SUCCESS;
}

td_s32 SS_Mkdir(const td_char *path, mode_t mode)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(path, TD_FAILURE);
    size_t len = strnlen(path, OT_APPCOMM_MAX_PATH_LEN);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(len > 0, TD_FAILURE);
    if (PathValidityCheck(path) == TD_FAILURE) {
        MLOGE("Invalid path.\n");
        return TD_FAILURE;
    }
    /* Add tail '/' if not exist */
    td_char dirName[OT_APPCOMM_MAX_PATH_LEN] = {0};
    if (path[len - 1] != '/') {
        (td_void)snprintf_truncated_s(dirName, sizeof(dirName), "%s/", path);
    } else {
        (td_void)snprintf_truncated_s(dirName, sizeof(dirName), "%s", path);
    }
    len = strnlen(dirName, OT_APPCOMM_MAX_PATH_LEN);
    /* Create Directory */
    for (td_u32 idx = 1; idx < len; idx++) {
        if (dirName[idx] != '/') {
            continue;
        }
        dirName[idx] = 0; /* Split DirName temporary */
        /* open & fsat way to avoid the TOCTOU coverity problem */
        td_s32 fd = open(dirName, O_RDONLY);
        if (fd < 0) {
            if (errno != ENOENT) {
                dirName[idx] = '/';
                continue;
            }
            /* dir not exist */
            if (mkdir(dirName, mode) < 0) {
                MLOGE("Failed to mkdir %s\n", dirName);
                return TD_FAILURE;
            }
        } else {
            struct stat stat;
            (td_void)fstat(fd, &stat);
            close(fd);
            if (S_ISDIR(stat.st_mode)) {
                dirName[idx] = '/';
                continue;
            }
            /* it is not a dir,Rename it */
            td_char dirNameBak[OT_APPCOMM_MAX_PATH_LEN] = {0};
            (td_void)snprintf_truncated_s(dirNameBak, OT_APPCOMM_MAX_PATH_LEN, "%s%s", dirName, ".BAK");
            (td_void)rename(dirName, dirNameBak);
            /* create dir */
            if (mkdir(dirName, mode) < 0) {
                MLOGE("Failed to mkdir %s\n", dirName);
                return TD_FAILURE;
            }
        }
        dirName[idx] = '/';
    }
    return TD_SUCCESS;
}

static const td_char *GetCmdInWhiteList(const td_char *cmd)
{
    const td_char *whiteList[] = {
        "fdisk -l | grep /dev/mmcblk0p1",
        "fdisk -l | grep /dev/mmcblk1p1",
        "echo -e \"t\nb\n1\nb\nw\n\" | fdisk /dev/mmcblk0",
        "echo -e \"t\nb\n1\nb\nw\n\" | fdisk /dev/mmcblk1",
        "echo -e \"d\n1\nd\n2\nd\n3\nd\nn\np\n1\n\n\n\n\nt\nb\nw\n\" | fdisk /dev/mmcblk0",
        "echo -e \"d\n1\nd\n2\nd\n3\nd\nn\np\n1\n\n\n\n\nt\nb\nw\n\" | fdisk /dev/mmcblk1",
        "echo 3 > /proc/sys/vm/drop_caches",
        "echo 256 > /sys/block/mmcblk0/queue/nr_requests",
        "echo 256 > /sys/block/mmcblk1/queue/nr_requests",
        "/app/debug_coredump mount",
        "/app/debug_coredump umount",
        "ls /dev/mmc* -l",
        "lsof",
        "ps",
        "echo init > /sys/hisys/boot/plat",
        "echo init > /sys/hisys/boot/wifi",
        "/app/hostapd_run /app/hostapd.conf &",
        "/app/udhcpd /app/udhcpd.conf",
        "cp /mnt/lut /app/ -rf",
    };
    for (td_u32 i = 0; i < ARRAY_SIZE(whiteList); i++) {
        if (strcmp(whiteList[i], cmd) == 0) {
            return whiteList[i];
        }
    }
    MLOGE("cmd is not in white list.[%s]\n", cmd);
    return TD_NULL;
}

td_s32 SS_System(const td_char *cmd)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(cmd, TD_FAILURE); /* if cmdstring is TD_NULL return TD_FAILURE */
    const td_char *validCmd = GetCmdInWhiteList(cmd);
    OT_APPCOMM_RETURN_IF_PTR_NULL(validCmd, TD_FAILURE); /* if cmdstring is not in WhiteList return TD_FAILURE */
#ifndef __LITEOS__
    pid_t pid = vfork(); /* vfork,child process share resource with parent, not copy */
    if (pid < 0) {
        return TD_FAILURE; /* vfork fail */
    } else if (pid == 0) {
        /* child process */
        execl("/bin/sh", "sh", "-c", validCmd, (td_char *)TD_NULL);
        _exit(127); /* return 127 only exec fail;the chid procee is not exist normore if exec success */
    } else {
        /* parent process */
        td_s32 status;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                status = -1; /* return -1 when interrupted by signal except EINTR */
                break;
            }
        }
        MLOGI("pid status.[%d]\n", status);
        if (WIFEXITED((td_u32)status)) {
            return TD_SUCCESS;
        }
        return status; /* return the state of child progress if waitpid success */
    }
#else

    td_u32 ret = ShellMsgParse(validCmd);
    if (ret == OS_INVALID) {
        MLOGW("LITEOSOS is NOT SUPPORT system(%s) or failed\n", cmd);
        return TD_FAILURE;
    }
    SS_Usleep(1000U * 1000U); /* 200*1000->200ms because of asynchronous execution for ShellMsgParse */
    return TD_SUCCESS;
#endif
}

