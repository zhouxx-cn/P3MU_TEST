/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2025. All rights reserved.
 * Description: summarize disk usage of the set of files, recursively for directories.
 * Author: Software Develop Team
 * Create: 2018-1-10
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <limits.h>
#include "ss_appcomm_util.h"

static td_bool DU_DotOrDotDot(const char* s)
{
    if (s[0] == '.') {
        if (!s[1]) {
            return TD_TRUE;
        }
        if (s[1] == '.' && !s[2]) { // 2: max length
            return TD_TRUE;
        }
    }
    return TD_FALSE;
}

typedef struct {
    td_s32 slinkDepth;
    td_s32 duDepth;
    dev_t dirDev;
} DU_Context;

static td_char *DU_ConcatSubPathFile(const td_char *path, const td_char *f)
{
    if ((f != TD_NULL) && DU_DotOrDotDot(f)) {
        return TD_NULL;
    }
    const td_char *tmpPath = path;
    td_char *lc = TD_NULL;
    if (tmpPath && *tmpPath) {
        size_t sz = strnlen(tmpPath, PATH_MAX) - 1;
        tmpPath += sz;
        if ((td_u8)*tmpPath == '/') {
            lc = (td_char *)tmpPath;
        }
    }

    const td_char *fStart = f;
    while (*fStart != '\0') {
        if (*fStart != '/') {
            break;
        }
        fStart++;
    }
    td_char *string = TD_NULL;
    asprintf(&string, "%s%s%s", path, (lc == TD_NULL ? "/" : ""), fStart);
    return string;
}

static td_s32 DU_Stat(const td_char *filename, struct stat *statBuf)
{
    td_char dir[PATH_MAX + 1] = {0};
    if (realpath(filename, dir) == TD_NULL) {
        MLOGE("[%s] %s failed: %s\n", "realpath", filename, strerror(errno));
        return TD_FAILURE;
    }
    int fd = open(dir, O_RDONLY);      // avoid TOCTOU race
    if (fd == -1) {
        MLOGE("[%s] %s failed: %s\n", "open", dir, strerror(errno));
        return TD_FAILURE;
    }
    td_s32 ret = TD_SUCCESS;
    if (fstat(fd, statBuf) == -1) {
        MLOGE("[%s] %s failed: %s\n", "fstat", dir, strerror(errno));
        ret = TD_FAILURE;
    }
    close(fd);
    return ret;
}

static td_u64 DU_Recursive(const td_char *filename, DU_Context *ctx)
{
    ctx->slinkDepth = INT_MAX;
    struct stat statBuf;

    if (DU_Stat(filename, &statBuf) != TD_SUCCESS) {
        return 0;
    }

    if (ctx->duDepth == 0) {
        ctx->dirDev = (dev_t)statBuf.st_dev;
    } else if (ctx->dirDev != statBuf.st_dev) {
        return 0;
    }

    td_u64 sum = (td_u64)statBuf.st_blocks;

    if (S_ISLNK(statBuf.st_mode)) {
        if (ctx->slinkDepth > ctx->duDepth) {
            if (DU_Stat(filename, &statBuf) != 0) {
                return 0;
            }
            sum = (td_u64)statBuf.st_blocks;
        }
    }

    if (S_ISDIR(statBuf.st_mode)) {
        DIR *dir = opendir(filename);
        if (dir == TD_NULL) {
            return sum;
        }

        struct dirent *entry = readdir(dir);
        while (entry != TD_NULL) {
            td_char *newFile = DU_ConcatSubPathFile(filename, entry->d_name);
            entry = readdir(dir);
            if (newFile == TD_NULL) {
                continue;
            }
            ++ctx->duDepth;
            sum += DU_Recursive(newFile, ctx);
            --ctx->duDepth;
            OT_APPCOMM_SAFE_FREE(newFile);
        }
        closedir(dir);
    } else {
        if (ctx->duDepth != 0) {
            return sum;
        }
    }
    return sum;
}

/* -------------------------external function interface------------------------- */
td_s32 SS_Du(const td_char *path, td_u64 *kBytes)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(path, OT_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(kBytes, OT_EINVAL);
    *kBytes = 0;
    if (SS_PathIsDirectory(path) == 1) {
        DU_Context ctx = {0};
        td_u64 totalBlocks = DU_Recursive(path, &ctx);
#ifndef __LITEOS__
        if (totalBlocks > 0) {
            totalBlocks++;
            totalBlocks >>= 1;
        }
        *kBytes = totalBlocks;
        return TD_SUCCESS;
#else
        struct statfs fsStat;
        if (statfs(path, &fsStat) >= 0) {
            *kBytes = (totalBlocks * fsStat.f_bsize) >> 10; /* shitf 10 :bytes to kbytes */
            return TD_SUCCESS;
        }
        return OT_EINTER;
#endif
    } else if (SS_PathIsDirectory(path) == TD_FAILURE) {
        MLOGE("Invalid path or file.\n");
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}

