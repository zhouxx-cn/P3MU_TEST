/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: DTCF file manager function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#include "ss_filemng_dtcf.h"
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef __LITEOS__
#include <fs/fs.h>
#endif
#include "ss_eventhub.h"
#include "ss_appcomm_util.h"
#include "filemng_repairer.h"
#include "filemng_spacemonitor.h"
#ifdef SUPPORT_FILE_MARKER
#include "filemng_marker.h"
#endif

#if !defined(__LITEOS__) && !defined(__GLIBC__)
/* 移植适配（ThumbCam）：uClibc/musl 无 glibc 的 fallocate 声明与 FALLOC 宏，手工补齐；SDK 原条件仅覆盖 uClibc */
#include <sys/syscall.h>
#define FALLOC_FL_KEEP_SIZE 0x01
static inline int fallocate(int fd, int mode, off_t offset, off_t len)
{
    return syscall(__NR_fallocate, fd, mode, offset, 0, (td_u32)len, 0);
}
#endif

#define U32_MAX_NUM 4294967295U
#define FILEMNG_CHECK_DELAY 10
#define FILEMNG_PREALLOC_FILE_MAX_NUM 100
#define FILEMNG_PREALLOC_FILE_NAME_PREFIX ".PreAllocFile"

#define OT_DTCF_DIR_MODE    (0760)

typedef struct {
    td_u32 index;
    td_char filename[OT_APPCOMM_MAX_PATH_LEN];
} FILEMNG_PhotoQueue;

typedef struct {
    td_u32 count;
    FILEMNG_PhotoQueue *list;
} FILEMNG_PhotoCtx;

typedef struct {
    pthread_mutex_t mutex;
    td_bool init;
    FILEMNG_DiskState diskState;
    td_u32 recObjCnt;    /* record file object count */
    td_u32 emrRecObjCnt; /* emr record file object count */
    td_u32 photoObjCnt;  /* photo file object count */
    td_u32 totalObjCnt;  /* total file object count */
    OT_FILEMNG_CommCfg commCfg;
    OT_FILEMNG_DtcfCfg dtcfCfg;
    FILEMNG_PhotoCtx photoCtx[OT_FILEMNG_DTCF_MAX_PHOTO_DIR];
    td_s32 recordingCnt;
    td_u32 dirCnt;
    td_u32 maxDirCnt;
    OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT];
} FILEMNG_DtcfCtx;

static FILEMNG_DtcfCtx g_ctx = {
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .init = TD_FALSE,
};

/* -------------------------internal function interface------------------------- */
static td_void FILEMNG_CleanCtx(td_void)
{
    g_ctx.diskState = FILEMNG_DISK_STATE_NOT_AVAILABLE;
    g_ctx.recObjCnt = 0;
    g_ctx.emrRecObjCnt = 0;
    g_ctx.photoObjCnt = 0;
    g_ctx.totalObjCnt = 0;
    g_ctx.dirCnt = 0;
    g_ctx.maxDirCnt = 0;
    g_ctx.recordingCnt = 0;
    return;
}

static td_void FILEMNG_Disable(td_void)
{
    td_s32 ret = SS_DTCF_DeInit();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_DeInit fail:0x%x\n", ret);
    }
    FILEMNG_CleanCtx();
    return;
}

static td_void FILEMNG_DebugInfo(td_void)
{
    MLOGI("FileObjCount %u(movie:%u+emr:%u+photo:%u) \n", g_ctx.totalObjCnt, g_ctx.recObjCnt - g_ctx.emrRecObjCnt,
        g_ctx.emrRecObjCnt, g_ctx.photoObjCnt);
    return;
}

static td_void FILEMNG_GetFrontMovieSpace(td_u32 *mBytes)
{
    td_u64 kBytes = 0;
    td_u64 movieSpace = 0;
    td_char path[OT_APPCOMM_MAX_PATH_LEN];
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_FRONT], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_FRONT]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_FRONT_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_FRONT_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }
    if (movieSpace > (td_u64)U32_MAX_NUM << 10U) {
        *mBytes = U32_MAX_NUM;
        return;
    }
    *mBytes = (td_u32)(movieSpace >> 10U); /* shift right 10 bit, KB to MB */
    return;
}

static td_void FILEMNG_GetRearMovieSpace(td_u32 *mBytes)
{
    td_u64 kBytes = 0;
    td_u64 movieSpace = 0;
    td_char path[OT_APPCOMM_MAX_PATH_LEN];
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_REAR], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_REAR]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_REAR_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PARK_REAR_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        movieSpace += kBytes;
    }
    *mBytes = (td_u32)(movieSpace >> 10U); /* shift right 10 bit, KB to MB */
    return;
}

static td_void FILEMNG_GetMovieSpace(td_u32 *mBytes)
{
    td_u32 front;
    td_u32 rear;
    FILEMNG_GetFrontMovieSpace(&front);
    FILEMNG_GetRearMovieSpace(&rear);
    *mBytes = front + rear;
    return;
}

static td_void FILEMNG_GetEmrSpace(td_u32 *mBytes)
{
    td_u64 kBytes = 0;
    td_u64 emrSpace = 0;
    td_char path[OT_APPCOMM_MAX_PATH_LEN];

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT]);
        SS_Du((const td_char *)path, &kBytes);
        emrSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        emrSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR]);
        SS_Du((const td_char *)path, &kBytes);
        emrSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR_SUB], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR_SUB]);
        SS_Du((const td_char *)path, &kBytes);
        emrSpace += kBytes;
    }

    *mBytes = (td_u32)(emrSpace >> 10U); /* shift right 10 bit, KB to MB */
    return;
}

static td_void FILEMNG_GetPhotoSpace(td_u32 *mBytes)
{
    td_u64 kBytes = 0;
    td_u64 photoSpace = 0;
    td_char path[OT_APPCOMM_MAX_PATH_LEN];

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_FRONT], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_FRONT]);
        SS_Du((const td_char *)path, &kBytes);
        photoSpace += kBytes;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_REAR], OT_DIR_LEN_MAX) > 0) {
        snprintf_truncated_s(path, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir,
            g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_REAR]);
        SS_Du((const td_char *)path, &kBytes);
        photoSpace += kBytes;
    }

    *mBytes = (td_u32)(photoSpace >> 10U); /* shift right 10 bit, KB to MB */
    return;
}

static td_s32 FILEMNG_GetEmrCnt(td_u32 *count)
{
    td_u32 dirCount = 0;
    OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT];

    /* scan scope */
    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT], OT_DIR_LEN_MAX) > 0) {
        dirs[dirCount++] = DTCF_DIR_EMR_FRONT;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR], OT_DIR_LEN_MAX) > 0) {
        dirs[dirCount++] = DTCF_DIR_EMR_REAR;
    }

    if (dirCount > 0) {
        td_s32 ret = SS_DTCF_Scan(dirs, dirCount, count);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DTCF_Scan fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
    } else {
        *count = 0;
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_CreatePreAllocFile(const td_char *filename, td_u32 preAllocUnit)
{
    if (preAllocUnit == 0) {
        MLOGI("PreAllocation is turned off\n");
        return TD_SUCCESS;
    }
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath(filename, path, PATH_MAX, TD_FALSE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", filename);
        return OT_FILEMNG_EINTER;
    }
    td_s32 fd = open((const td_char *)path, O_CREAT | O_RDWR, S_IRWXU | S_IRWXG | S_IRWXO);
    if (fd < 0) {
        MLOGE("create prealloc file[%s] fail:%d\n", path, errno);
        return OT_FILEMNG_EINTER;
    }

    td_s32 ret = fallocate(fd, FALLOC_FL_KEEP_SIZE, 0, (off_t)preAllocUnit);
    if (ret != TD_SUCCESS) {
        MLOGE("fallocate error:%d\n", errno);
        (td_void)close(fd);
        return OT_FILEMNG_EINTER;
    }

    (td_void)ftruncate(fd, preAllocUnit);
    (td_void)close(fd);
    return FILEMNG_HideFile(filename, TD_TRUE);
}

static td_s32 FILEMNG_PreAllocFileCheck(const td_char *filename, td_u32 preAllocUnit)
{
    struct stat fileStat;
    if (stat(filename, &fileStat) != 0) {
        MLOGE("stat %s error:%d\n", filename, errno);
        return OT_FILEMNG_EINTER;
    }

    if (preAllocUnit != fileStat.st_size) {
        MLOGW("PreAllocFile(%lu) is not expected(%u)\n", (td_ulong)fileStat.st_size, preAllocUnit);
        return OT_FILEMNG_EINTER;
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_CreatePhotoPreallocFiles(OT_DTCF_DIR_E dir, td_u32 count)
{
    td_bool preAllocUnitChecked = TD_FALSE;
    td_u32 i, j;
    td_u32 dirIdx = dir - DTCF_DIR_PHOTO_FRONT;
    td_s32 ret;
    for (i = 0, j = count - 1; i < g_ctx.dtcfCfg.preAllocCnt[dirIdx]; i++) {
        if (i + count < g_ctx.dtcfCfg.preAllocCnt[dirIdx]) {
            /* New pre allocated files join the team at first. */
            td_u32 number = g_ctx.dtcfCfg.preAllocCnt[dirIdx] - count - i - 1;
            snprintf_truncated_s(g_ctx.photoCtx[dirIdx].list[i].filename, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s/%s_%02u",
                g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir, g_ctx.dtcfCfg.dirNames[dir],
                FILEMNG_PREALLOC_FILE_NAME_PREFIX, number);
            ret = access((const td_char *)g_ctx.photoCtx[dirIdx].list[i].filename, F_OK);
            if (ret != 0) {
                /* PreAllocFile not exist, create it */
                ret = FILEMNG_CreatePreAllocFile((const td_char *)g_ctx.photoCtx[dirIdx].list[i].filename,
                    g_ctx.dtcfCfg.preAllocUnit[dirIdx]);
                OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "FILEMNG_CreatePreAllocFile");
            } else if (preAllocUnitChecked == TD_FALSE) {
                /* PreAllocFile exist, check filesize is expected or not */
                ret = FILEMNG_PreAllocFileCheck((const td_char *)g_ctx.photoCtx[dirIdx].list[i].filename,
                    g_ctx.dtcfCfg.preAllocUnit[dirIdx]);
                OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EUNIDENTIFICATION, "FILEMNG_PreAllocFileCheck");
                preAllocUnitChecked = TD_TRUE; /* Check each directory only once to improve performance */
            }
        } else {
            /* then existing files join the team */
            OT_DTCF_DIR_E dirType;
            ret = SS_DTCF_GetFileByIndex(j, g_ctx.photoCtx[dirIdx].list[i].filename, OT_APPCOMM_MAX_PATH_LEN, &dirType);
            if (ret != TD_SUCCESS) {
                MLOGE("SS_DTCF_GetFileByIndex fail:0x%x\n", ret);
                return OT_FILEMNG_EINTER;
            }
            j--;
        }
        g_ctx.photoCtx[dirIdx].list[i].index = i;
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_GetPhotoCntByDir(OT_DTCF_DIR_E dir, td_u32 *count)
{
    td_u32 dirIdx = dir - DTCF_DIR_PHOTO_FRONT;
    OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT] = { dir };
    td_s32 ret = SS_DTCF_Scan(dirs, 1, count);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_Scan fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }

    if (g_ctx.dtcfCfg.preAllocCnt[dirIdx] > 0) {
        if (*count > g_ctx.dtcfCfg.preAllocCnt[dirIdx]) {
            MLOGW("The count of photos %u is over pre allocation %u\n", *count, g_ctx.dtcfCfg.preAllocCnt[dirIdx]);
        }
        /* create prealloc photo files */
        ret = FILEMNG_CreatePhotoPreallocFiles(dir, *count);
        if (ret == OT_FILEMNG_EUNIDENTIFICATION) {
            OT_EVENT_S event = {
                .EventID = OT_EVENT_FILEMNG_UNIDENTIFICATION
            };
            SS_EVTHUB_Publish(&event);
        }
    }
    return ret;
}

static td_s32 FILEMNG_GetPhotoCnt(td_u32 *count)
{
    td_s32 ret;
    *count = 0;

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_FRONT], OT_DIR_LEN_MAX) > 0) {
        ret = FILEMNG_GetPhotoCntByDir(DTCF_DIR_PHOTO_FRONT, &g_ctx.photoCtx[0].count);
        if (ret != TD_SUCCESS) {
            MLOGE("FILEMNG_GetPhotoCntByDir fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }

        *count += g_ctx.photoCtx[0].count;
    }

    if (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_PHOTO_REAR], OT_DIR_LEN_MAX) > 0) {
        ret = FILEMNG_GetPhotoCntByDir(DTCF_DIR_PHOTO_REAR, &g_ctx.photoCtx[1].count);
        if (ret != TD_SUCCESS) {
            MLOGE("FILEMNG_GetPhotoCntByDir fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }

        *count += g_ctx.photoCtx[1].count;
    }

    return TD_SUCCESS;
}

static td_u32 FILEMNG_GetMaxScanScope(OT_DTCF_DIR_E *dirs, td_u32 count)
{
    td_u32 dirCnt = 0;
    const OT_DTCF_DIR_E dirList[] = {
        DTCF_DIR_EMR_FRONT, DTCF_DIR_NORM_FRONT, DTCF_DIR_PARK_FRONT, DTCF_DIR_EMR_REAR,
        DTCF_DIR_NORM_REAR, DTCF_DIR_PARK_REAR, DTCF_DIR_PHOTO_FRONT, DTCF_DIR_PHOTO_REAR
    };
    for (td_u32 i = 0; i < ARRAY_SIZE(dirList); i++) {
        if (dirCnt >= count) {
            break;
        }
        OT_DTCF_DIR_E dirType = dirList[i];
        if (strnlen(g_ctx.dtcfCfg.dirNames[dirType], OT_DIR_LEN_MAX) > 0) {
            dirs[dirCnt++] = dirType;
        }
    }
    return dirCnt;
}

static td_s32 FILEMNG_GetTotalCnt(td_u32 *count)
{
    OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT];
    /* scan scope */
    td_u32 dirCnt = FILEMNG_GetMaxScanScope(dirs, DTCF_DIR_BUTT);
    if (dirCnt > 0) {
        td_s32 ret = SS_DTCF_Scan(dirs, dirCnt, &g_ctx.totalObjCnt);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DTCF_Scan fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
    } else {
        *count = 0;
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_AddRecord(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    g_ctx.recordingCnt--;
    MLOGD("g_ctx.recordingCnt=%d\n", g_ctx.recordingCnt);
    td_s32 ret = SS_DTCF_AddFile(filePath, dir);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_AddFile fail:0x%x\n", ret);
        if (ret == OT_DTCF_SAME_FILENAME_PATH) {
            return OT_FILEMNG_EEXIST;
        }
        return OT_FILEMNG_EINVAL;
    } else {
        if ((dir == DTCF_DIR_EMR_FRONT) || (dir == DTCF_DIR_EMR_REAR)) {
            MLOGE("please call SS_FILEMNG_RenameEmrFile to add emr record file name.");
            return OT_FILEMNG_EINVAL;
        }
        g_ctx.recObjCnt++;
    }

    return TD_SUCCESS;
}

static td_s32 FILEMNG_AddPhoto(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_s32 ret = SS_DTCF_AddFile(filePath, dir);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_AddFile fail:0x%x\n", ret);
        if (ret == OT_DTCF_SAME_FILENAME_PATH) {
            return OT_FILEMNG_EEXIST;
        }
        return OT_FILEMNG_EINVAL;
    } else {
        g_ctx.photoCtx[dir - DTCF_DIR_PHOTO_FRONT].count++;
        g_ctx.photoObjCnt++;
    }

    return TD_SUCCESS;
}

static td_s32 FILEMNG_AddFile(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_s32 ret;
    if (g_ctx.dirCnt < g_ctx.maxDirCnt) {
        /* restores the scope to the maximum */
        ret = FILEMNG_GetTotalCnt(&g_ctx.totalObjCnt);
        if (ret != TD_SUCCESS) {
            MLOGE("FILEMNG_GetTotalCnt fail:0x%x\n", ret);
            goto END;
        }
    }
    if ((dir == DTCF_DIR_PHOTO_FRONT) || (dir == DTCF_DIR_PHOTO_REAR)) {
        ret = FILEMNG_AddPhoto(filePath, dir);
    } else {
        ret = FILEMNG_AddRecord(filePath, dir);
    }
END:
    if (g_ctx.dirCnt < g_ctx.maxDirCnt) {
        td_u32 fileObjCnt;
        if (SS_DTCF_Scan(g_ctx.dirs, g_ctx.dirCnt, &fileObjCnt) != TD_SUCCESS) {
            MLOGE("SS_DTCF_Scan fail\n");
        }
    }
    return ret;
}

static td_void FILEMNG_RenameSubEmrFile(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_char subFilePath[OT_APPCOMM_MAX_PATH_LEN];
    td_char subDstFilePath[OT_APPCOMM_MAX_PATH_LEN];
    if ((dir == DTCF_DIR_NORM_FRONT) &&
        (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT_SUB], OT_DIR_LEN_MAX) > 0) &&
        (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT_SUB], OT_DIR_LEN_MAX) > 0)) {
        SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_NORM_FRONT_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        SS_DTCF_GetEmrFilePath(subFilePath, subDstFilePath, OT_APPCOMM_MAX_PATH_LEN);
        (td_void)rename(subFilePath, subDstFilePath);
    }
    if ((dir == DTCF_DIR_NORM_REAR) && (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR_SUB], OT_DIR_LEN_MAX) > 0) &&
        (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR_SUB], OT_DIR_LEN_MAX) > 0)) {
        SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_NORM_REAR_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        SS_DTCF_GetEmrFilePath(subFilePath, subDstFilePath, OT_APPCOMM_MAX_PATH_LEN);
        (td_void)rename(subFilePath, subDstFilePath);
    }
}

static td_s32 FILEMNG_RenameMainEmrFile(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_char srcFileName[OT_APPCOMM_MAX_PATH_LEN];
    OT_DTCF_DIR_E srcDir = DTCF_DIR_BUTT;
    td_u32 fileAmount = g_ctx.totalObjCnt;
    for (td_u32 i = 0; i < g_ctx.totalObjCnt; i++) {
        td_s32 ret = SS_DTCF_GetFileByIndex(i, srcFileName, OT_APPCOMM_MAX_PATH_LEN, &srcDir);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DTCF_GetFileByIndex fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        if ((strncmp(filePath, srcFileName, OT_APPCOMM_MAX_PATH_LEN) == 0) && (dir == srcDir)) {
            SS_DTCF_DelFileByIndex(i, &fileAmount);
            td_char dstFileName[OT_APPCOMM_MAX_PATH_LEN];
            SS_DTCF_GetEmrFilePath(filePath, dstFileName, OT_APPCOMM_MAX_PATH_LEN);
            (td_void)rename(filePath, dstFileName);
            if (dir == DTCF_DIR_NORM_FRONT) {
                SS_DTCF_AddFile((const td_char *)dstFileName, DTCF_DIR_EMR_FRONT);
            } else if (dir == DTCF_DIR_NORM_REAR) {
                SS_DTCF_AddFile((const td_char *)dstFileName, DTCF_DIR_EMR_REAR);
            } else {
                MLOGE("file:%s Dir:%d is not norm record path.\n", filePath, dir);
                return OT_FILEMNG_EINTER;
            }
            g_ctx.emrRecObjCnt++;
            g_ctx.totalObjCnt = g_ctx.photoObjCnt + g_ctx.recObjCnt;
            FILEMNG_DebugInfo();
            return TD_SUCCESS;
        }
    }
    MLOGE("file:%s was not found.\n", filePath);
    return OT_FILEMNG_EINTER;
}

static td_void FILEMNG_RemoveEmrSubRecord(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_s32 ret;
    td_char subFilePath[OT_APPCOMM_MAX_PATH_LEN];
    if ((dir == DTCF_DIR_EMR_FRONT) && (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_FRONT_SUB], OT_DIR_LEN_MAX) > 0)) {
        ret = SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_EMR_FRONT_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        if (ret == TD_SUCCESS) {
            MLOGI("remove(%s)\n", subFilePath);
            (td_void)remove(subFilePath);
        } else {
            MLOGE("SS_DTCF_GetRelatedFilePath fail:0x%x\n", ret);
            return;
        }
    }
    if ((dir == DTCF_DIR_EMR_REAR) && (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_EMR_REAR_SUB], OT_DIR_LEN_MAX) > 0)) {
        ret = SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_EMR_REAR_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        if (ret == TD_SUCCESS) {
            MLOGI("remove(%s)\n", subFilePath);
            (td_void)remove(subFilePath);
        } else {
            MLOGE("FILEMNG_RemoveEmrSubRecord:SS_DTCF_GetRelatedFilePath fail:0x%x\n", ret);
            return;
        }
    }
    return;
}

static td_void FILEMNG_RemoveNormSubRecord(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_s32 ret;
    td_char subFilePath[OT_APPCOMM_MAX_PATH_LEN];
    if ((dir == DTCF_DIR_NORM_FRONT) &&
        (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT_SUB], OT_DIR_LEN_MAX) > 0)) {
        ret = SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_NORM_FRONT_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        if (ret == TD_SUCCESS) {
            MLOGI("remove(%s)\n", subFilePath);
            (td_void)remove(subFilePath);
        } else {
            MLOGE("SS_DTCF_GetRelatedFilePath fail:0x%x\n", ret);
            return;
        }
    }
    if ((dir == DTCF_DIR_NORM_REAR) && (strnlen(g_ctx.dtcfCfg.dirNames[DTCF_DIR_NORM_REAR_SUB], OT_DIR_LEN_MAX) > 0)) {
        ret = SS_DTCF_GetRelatedFilePath(filePath, DTCF_DIR_NORM_REAR_SUB, subFilePath, OT_APPCOMM_MAX_PATH_LEN);
        if (ret == TD_SUCCESS) {
            MLOGI("remove(%s)\n", subFilePath);
            (td_void)remove(subFilePath);
        } else {
            MLOGE("FILEMNG_RemoveNormSubRecord:SS_DTCF_GetRelatedFilePath fail:0x%x\n", ret);
            return;
        }
    }
    return;
}

static td_s32 FILEMNG_RemoveRecord(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    if ((dir == DTCF_DIR_EMR_FRONT) || (dir == DTCF_DIR_EMR_REAR)) {
        FILEMNG_RemoveEmrSubRecord(filePath, dir);
        if (g_ctx.emrRecObjCnt > 0) {
            g_ctx.emrRecObjCnt--;
        } else {
            MLOGE("g_ctx.emrRecObjCnt is not correct\n");
            return OT_FILEMNG_EINTER;
        }
    } else {
        FILEMNG_RemoveNormSubRecord(filePath, dir);
    }
    MLOGI("remove(%s)\n", filePath);
    (td_void)remove(filePath);
    if (g_ctx.recObjCnt > 0) {
        g_ctx.recObjCnt--;
        g_ctx.totalObjCnt = g_ctx.photoObjCnt + g_ctx.recObjCnt;
    } else {
        MLOGE("g_ctx.recObjCnt is not correct\n");
        return OT_FILEMNG_EINTER;
    }
    return TD_SUCCESS;
}

static td_void FILEMNG_UpdatePhotoList(const td_char *filePath, OT_DTCF_DIR_E dir, td_u32 fileIdx)
{
    td_u32 dirIdx = dir - DTCF_DIR_PHOTO_FRONT;
    if (dirIdx >= OT_FILEMNG_DTCF_MAX_PHOTO_DIR) {
        MLOGE("dirIdx:%u is invalid\n", dirIdx);
        return;
    }
    td_u32 freeIndex =
        g_ctx.dtcfCfg.preAllocCnt[dirIdx] - MIN(g_ctx.photoCtx[dirIdx].count, g_ctx.dtcfCfg.preAllocCnt[dirIdx]);
    snprintf_truncated_s(g_ctx.photoCtx[dirIdx].list[fileIdx].filename, OT_APPCOMM_MAX_PATH_LEN, "%s%s/%s/%s_%02u",
        g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir, g_ctx.dtcfCfg.dirNames[dir], FILEMNG_PREALLOC_FILE_NAME_PREFIX,
        freeIndex);
    (td_void)rename(filePath, g_ctx.photoCtx[dirIdx].list[fileIdx].filename);
    MLOGI("rename %s to %s\n", filePath, g_ctx.photoCtx[dirIdx].list[fileIdx].filename);
    FILEMNG_HideFile(g_ctx.photoCtx[dirIdx].list[fileIdx].filename, TD_TRUE);

    /* increase the indexes of other files */
    for (td_u32 j = 0; j < g_ctx.dtcfCfg.preAllocCnt[dirIdx]; j++) {
        if (g_ctx.photoCtx[dirIdx].list[j].index < g_ctx.photoCtx[dirIdx].list[fileIdx].index) {
            g_ctx.photoCtx[dirIdx].list[j].index++;
        }
    }
    g_ctx.photoCtx[dirIdx].list[fileIdx].index = 0;
}

static td_s32 FILEMNG_RemovePhoto(const td_char *filePath, OT_DTCF_DIR_E dir)
{
    td_u32 dirIdx = dir - DTCF_DIR_PHOTO_FRONT;
    if (dirIdx >= OT_FILEMNG_DTCF_MAX_PHOTO_DIR) {
        MLOGE("dirIdx:%u is invalid\n", dirIdx);
        return OT_FILEMNG_EINVAL;
    }
    if (g_ctx.dtcfCfg.preAllocCnt[dirIdx] > 0) {
        td_u32 i;
        for (i = 0; i < g_ctx.dtcfCfg.preAllocCnt[dirIdx]; i++) {
            /* search file in team */
            if (strncmp(g_ctx.photoCtx[dirIdx].list[i].filename, filePath, OT_APPCOMM_MAX_PATH_LEN) == 0) {
                break;
            }
        }

        if (i == g_ctx.dtcfCfg.preAllocCnt[dirIdx]) {
            /* file is not in the team,just remove it */
            MLOGI("remove(%s)\n", filePath);
            (td_void)remove(filePath);
        } else {
            /* file is in the team,rename it and set it's index to team header */
            FILEMNG_UpdatePhotoList(filePath, dir, i);
        }
    } else {
        MLOGI("remove(%s)\n", filePath);
        (td_void)remove(filePath);
    }

    if (g_ctx.photoCtx[dirIdx].count > 0) {
        g_ctx.photoCtx[dirIdx].count--;
        g_ctx.photoObjCnt--;
        g_ctx.totalObjCnt = g_ctx.photoObjCnt + g_ctx.recObjCnt;
    } else {
        MLOGE("g_ctx.photoCtx[%d].u32Count is not correct\n", dirIdx);
        return OT_FILEMNG_EINTER;
    }

    return TD_SUCCESS;
}

static OT_DTCF_DIR_E FILEMNG_GetSubDirType(OT_DTCF_DIR_E dir)
{
    switch (dir) {
        case DTCF_DIR_EMR_FRONT:
            return DTCF_DIR_EMR_FRONT_SUB;
        case DTCF_DIR_NORM_FRONT:
            return DTCF_DIR_NORM_FRONT_SUB;
        case DTCF_DIR_PARK_FRONT:
            return DTCF_DIR_PARK_FRONT_SUB;
        case DTCF_DIR_EMR_REAR:
            return DTCF_DIR_EMR_REAR_SUB;
        case DTCF_DIR_NORM_REAR:
            return DTCF_DIR_NORM_REAR_SUB;
        case DTCF_DIR_PARK_REAR:
            return DTCF_DIR_PARK_REAR_SUB;
        default:
            return DTCF_DIR_BUTT;
    }
}

static td_s32 FILEMNG_GenerateRecordName(OT_DTCF_FILE_TYPE_E type, OT_DTCF_DIR_E dir, OT_FILEMNG_FileObjNames *filename)
{
    OT_DTCF_DIR_E subDir = FILEMNG_GetSubDirType(dir);
    if (subDir == DTCF_DIR_BUTT) {
        MLOGE("FILEMNG_GetSubDirType fail\n");
        return OT_FILEMNG_EINVAL;
    }
    td_s32 ret = SS_DTCF_CreateFilePath(type, dir, filename->filename[0], OT_APPCOMM_MAX_PATH_LEN);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_CreateFilePath fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    filename->fileCnt++;
    if (strnlen(g_ctx.dtcfCfg.dirNames[subDir], OT_DIR_LEN_MAX)) {
        ret = SS_DTCF_GetRelatedFilePath(filename->filename[0], subDir, filename->filename[1], OT_APPCOMM_MAX_PATH_LEN);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DTCF_GetRelatedFilePath fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        filename->fileCnt++;
    }

    if (g_ctx.commCfg.repairCfg.enable == TD_TRUE) {
        for (td_u8 i = 0; i < filename->fileCnt; i++) {
            FILEMNG_REPAIRER_Backup(filename->filename[i]);
        }
    }

    FILEMNG_SPACEMONITOR_CheckSpace();
    g_ctx.recordingCnt++;
    MLOGD("g_ctx.recordingCnt=%d\n", g_ctx.recordingCnt);
    return TD_SUCCESS;
}

static td_s32 FILEMNG_DelFileInList(const td_char *filePath, OT_DTCF_DIR_E dir, td_u32 dirIdx)
{
    OT_DTCF_DIR_E dirType = DTCF_DIR_BUTT;
    td_s32 ret = SS_DTCF_GetFileDirType(filePath, &dirType);
    if ((ret == TD_SUCCESS) && (dirType == dir)) {
        for (td_u32 j = 0; j < g_ctx.totalObjCnt; j++) {
            td_char filename[OT_APPCOMM_MAX_PATH_LEN];
            ret = SS_DTCF_GetFileByIndex(j, filename, OT_APPCOMM_MAX_PATH_LEN, &dirType);
            OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DTCF_GetFileByIndex");
            if (!strncmp(filePath, filename, OT_APPCOMM_MAX_PATH_LEN)) {
                td_u32 fileAmount;
                SS_DTCF_DelFileByIndex(j, &fileAmount);
                g_ctx.photoCtx[dirIdx].count--;
                g_ctx.photoObjCnt--;
                g_ctx.totalObjCnt--;
                break;
            }
        }
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_GeneratePhotoName(OT_DTCF_FILE_TYPE_E type, OT_DTCF_DIR_E dir, td_bool preAlloc,
    OT_FILEMNG_FileObjNames *fileObjName)
{
    td_s32 ret = SS_DTCF_CreateFilePath(type, dir, fileObjName->filename[0], OT_APPCOMM_MAX_PATH_LEN);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    fileObjName->fileCnt = 1;

    if ((preAlloc == TD_FALSE) || (g_ctx.dtcfCfg.preAllocCnt[0] == 0)) {
        FILEMNG_SPACEMONITOR_CheckSpace();
        return TD_SUCCESS;
    }
    td_u32 dirIdx = dir - DTCF_DIR_PHOTO_FRONT;
    if (dirIdx >= OT_FILEMNG_DTCF_MAX_PHOTO_DIR) {
        MLOGE("dirIdx:%u is invalid\n", dirIdx);
        return OT_FILEMNG_EINVAL;
    }
    for (td_u32 i = 0; i < g_ctx.dtcfCfg.preAllocCnt[dirIdx]; i++) {
        if (g_ctx.photoCtx[dirIdx].list[i].index == 0) {
            g_ctx.photoCtx[dirIdx].list[i].index = g_ctx.dtcfCfg.preAllocCnt[dirIdx] - 1;
            (td_void)rename(g_ctx.photoCtx[dirIdx].list[i].filename, fileObjName->filename[0]);
            FILEMNG_HideFile(fileObjName->filename[0], TD_FALSE);

            ret = FILEMNG_DelFileInList(g_ctx.photoCtx[dirIdx].list[i].filename, dir, dirIdx);
            OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);

            MLOGI("rename %s to %s\n", g_ctx.photoCtx[dirIdx].list[i].filename, fileObjName->filename[0]);
            snprintf_truncated_s(g_ctx.photoCtx[dirIdx].list[i].filename, OT_APPCOMM_MAX_PATH_LEN, "%s",
                fileObjName->filename[0]);
        } else {
            g_ctx.photoCtx[dirIdx].list[i].index--;
        }
    }
    return TD_SUCCESS;
}

static td_void FILEMNG_GetRatioSpace(td_u32 *movieSpace, td_u32 *emrSpace)
{
    FILEMNG_GetMovieSpace(movieSpace);
    FILEMNG_GetEmrSpace(emrSpace);
}

static td_s32 FILEMNG_WaitScanCompleted(td_void)
{
#define COVER_TIMEOUT_MS 2000
#define COVER_TIMEINTERVAL_MS 500U
    td_s32 timeOutMs = COVER_TIMEOUT_MS;
    while (timeOutMs > 0) {
        if (g_ctx.diskState != FILEMNG_DISK_STATE_SCAN_COMPLETED) {
            MLOGI("wait disk scan completed...\n");
            SS_Usleep(COVER_TIMEINTERVAL_MS * 1000U); /* 1000: msec to usec */
            timeOutMs -= COVER_TIMEINTERVAL_MS;
        } else {
            return TD_SUCCESS;
        }
    }
    return TD_FAILURE;
}

static td_void FILEMNG_RemoveOldestRecord(const OT_DTCF_DIR_E *dirScope, td_u32 dirCnt)
{
    td_u32 index;
    td_char absPath[OT_APPCOMM_MAX_PATH_LEN];
    OT_DTCF_DIR_E dir;
    struct stat fileStat;
    td_u32 fileAmount;
    td_u32 removeSize = 0;
    do {
        td_s32 ret = SS_DTCF_GetOldestFileIndex((OT_DTCF_DIR_E *)dirScope, dirCnt, &index);
        if (ret == TD_SUCCESS) {
            SS_DTCF_GetFileByIndex(index, absPath, OT_APPCOMM_MAX_PATH_LEN, &dir);
            (td_void)stat(absPath, &fileStat);
            SS_DTCF_DelFileByIndex(index, &fileAmount);
            FILEMNG_RemoveRecord((const td_char *)absPath, dir);
            removeSize += ((td_u32)fileStat.st_size >> 20U); /* right shift 20: Byte to MBytes */
        } else {
            MLOGE("SS_DTCF_GetOldestFileIndex fail:0x%x\n", ret);
            break;
        }
    } while (removeSize <= (g_ctx.dtcfCfg.guaranteedStage - g_ctx.dtcfCfg.warningStage));
}

static td_s32 FILEMNG_UpdateFileCnt(td_void)
{
    td_s32 ret = FILEMNG_GetEmrCnt(&g_ctx.emrRecObjCnt);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = FILEMNG_GetPhotoCnt(&g_ctx.photoObjCnt);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = FILEMNG_GetTotalCnt(&g_ctx.totalObjCnt);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    g_ctx.recObjCnt = g_ctx.totalObjCnt - g_ctx.photoObjCnt;
    return TD_SUCCESS;
}

static td_s32 FILEMNG_DtcfCover(td_u32 fullFlag)
{
    td_s32 ret = FILEMNG_WaitScanCompleted();
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "FILEMNG_DTCF_WaitScanCompleted");
    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.recordingCnt == 0) {
        MLOGW("record is stopped,need not to cover old files.\n");
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return OT_FILEMNG_EBUSY;
    }
    if (g_ctx.dirCnt < g_ctx.maxDirCnt) {
        ret = FILEMNG_UpdateFileCnt();
        if (ret != TD_SUCCESS) {
            MLOGE("FILEMNG_GetTotalCnt fail:0x%x\n", ret);
            goto END;
        }
    }
    FILEMNG_DebugInfo();
    if (g_ctx.totalObjCnt == 0) {
        OT_EVENT_S event;
        event.EventID = OT_EVENT_FILEMNG_UNIDENTIFICATION;
        SS_EVTHUB_Publish(&event);
        goto END;
    }
    if ((SPACEMONITOR_MASK_EMRFULL & fullFlag) == SPACEMONITOR_MASK_EMRFULL) {
        const OT_DTCF_DIR_E emrDirs[] = { DTCF_DIR_EMR_FRONT, DTCF_DIR_EMR_REAR };
        FILEMNG_RemoveOldestRecord(emrDirs, ARRAY_SIZE(emrDirs)); /* remove emr */
    }
    if (((SPACEMONITOR_MASK_TOTALFULL & fullFlag) == SPACEMONITOR_MASK_TOTALFULL) ||
        ((SPACEMONITOR_MASK_MOVIEFULL & fullFlag) == SPACEMONITOR_MASK_MOVIEFULL)) {
        const OT_DTCF_DIR_E noEmrDirs[] = {
            DTCF_DIR_NORM_FRONT, DTCF_DIR_NORM_REAR, DTCF_DIR_PARK_FRONT, DTCF_DIR_PARK_REAR
        };
        FILEMNG_RemoveOldestRecord(noEmrDirs, ARRAY_SIZE(noEmrDirs)); /* remove movies */
    }
    FILEMNG_DebugInfo();
END:
    if (g_ctx.dirCnt < g_ctx.maxDirCnt) {
        td_u32 fileObjCnt;
        ret = SS_DTCF_Scan(g_ctx.dirs, g_ctx.dirCnt, &fileObjCnt);
        OT_APPCOMM_LOG_IF_EXPR_FALSE((ret == TD_SUCCESS), "SS_DTCF_Scan fail");
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

static td_s32 FILEMNG_CheckInitCommCfg(const OT_FILEMNG_CommCfg *cfg)
{
    if (strnlen(cfg->mntPath, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN) {
        MLOGE("cfg->mntPath length[%zu]\n", strnlen(cfg->mntPath, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }
    if (SS_PathIsDirectory(cfg->mntPath) != 1) {
        MLOGE("cfg->mntPath[%s] is not directory\n", cfg->mntPath);
        return OT_FILEMNG_ENOTREADY;
    }
#ifndef SUPPORT_CUSTOM_BACKUP_FILE
    if ((strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN) == 0) ||
        (strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN)) {
        MLOGE("cfg->repairCfg.rootPath length[%zu]\n", strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }

    if ((strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN) == 0) ||
        (strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN)) {
        MLOGE("cfg->repairCfg.topDirName length[%zu]\n", strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }

    if (strstr(cfg->repairCfg.topDirName, "/") != TD_NULL) {
        MLOGE("cfg->repairCfg.topDirName[%s] contain '/'\n", cfg->repairCfg.topDirName);
        return OT_FILEMNG_EINVAL;
    }
#endif
    return TD_SUCCESS;
}

static td_s32 FILEMNG_CheckInitDtcfCfg(const OT_FILEMNG_DtcfCfg *dtcfCfg)
{
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(dtcfCfg->sharePercent < 100, OT_FILEMNG_EINVAL); /* 100: percent */

    td_u32 dirIdx;
    td_u32 dirCnt = 0;
    for (dirIdx = 0; dirIdx < DTCF_DIR_BUTT; ++dirIdx) {
        if (strnlen(dtcfCfg->dirNames[dirIdx], OT_DIR_LEN_MAX) > 0) {
            if (strnlen(dtcfCfg->dirNames[dirIdx], OT_DIR_LEN_MAX) >= OT_DIR_LEN_MAX) {
                MLOGE("dtcfCfg->dirNames[%u] length[%zu]\n",
                    dirIdx, strnlen(dtcfCfg->dirNames[dirIdx], OT_APPCOMM_MAX_PATH_LEN));
                return OT_FILEMNG_EINVAL;
            }
            if (strstr(dtcfCfg->dirNames[dirIdx], "/") != TD_NULL) {
                MLOGE("dtcfCfg->dirNames[dirIdx]: [%s] contain '/'\n", dtcfCfg->dirNames[dirIdx]);
                return OT_FILEMNG_EINVAL;
            }
            ++dirCnt;
        }
    }
    if (dirCnt == 0) {
        MLOGE("All dtcfCfg->dirNames is null\n");
        return OT_FILEMNG_EINVAL;
    }

    for (dirIdx = 0; dirIdx < OT_FILEMNG_DTCF_MAX_PHOTO_DIR; dirIdx++) {
        if (strnlen(dtcfCfg->dirNames[dirIdx + DTCF_DIR_PHOTO_FRONT], OT_DIR_LEN_MAX) > 0) {
            OT_APPCOMM_RETURN_IF_EXPR_FALSE(dtcfCfg->preAllocCnt[dirIdx] <= FILEMNG_PREALLOC_FILE_MAX_NUM,
                OT_FILEMNG_EINVAL);
            if (dtcfCfg->preAllocCnt[dirIdx] > 0) {
                OT_APPCOMM_RETURN_IF_EXPR_FALSE(dtcfCfg->preAllocUnit[dirIdx] > 0, OT_FILEMNG_EINVAL);
            }
        }
    }

    if (dtcfCfg->guaranteedStage != 0) {
        OT_APPCOMM_RETURN_IF_EXPR_FALSE(dtcfCfg->guaranteedStage >= dtcfCfg->warningStage, OT_FILEMNG_EINVAL);
    }

    if (strnlen(dtcfCfg->rootDir, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN) {
        MLOGE("dtcfCfg->rootDir length[%zu]\n", strnlen(dtcfCfg->rootDir, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }

    if (strstr(dtcfCfg->rootDir, "/") != TD_NULL) {
        MLOGE("dtcfCfg->rootDir[%s] contain '/'\n", dtcfCfg->rootDir);
        return OT_FILEMNG_EINVAL;
    }

    return TD_SUCCESS;
}

static td_s32 FILEMNG_CheckInitCfg(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DtcfCfg *dtcfCfg)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(cfg, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(dtcfCfg, OT_FILEMNG_EINVAL);

    td_s32 ret;

    ret = FILEMNG_CheckInitCommCfg(cfg);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    ret = FILEMNG_CheckInitDtcfCfg(dtcfCfg);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    return TD_SUCCESS;
}

static td_s32 FILEMNG_PreAllocPhotoDirInit(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DtcfCfg *dtcfCfg)
{
    FILEMNG_CleanCtx();
    g_ctx.commCfg = *cfg;
    g_ctx.dtcfCfg = *dtcfCfg;
    for (td_u32 dirIdx = 0; dirIdx < OT_FILEMNG_DTCF_MAX_PHOTO_DIR; dirIdx++) {
        if ((g_ctx.dtcfCfg.preAllocCnt[dirIdx] > 0) &&
            (strnlen(g_ctx.dtcfCfg.dirNames[dirIdx + DTCF_DIR_PHOTO_FRONT], OT_DIR_LEN_MAX) > 0)) {
            g_ctx.photoCtx[dirIdx].list =
                (FILEMNG_PhotoQueue *)SS_SafeMalloc(g_ctx.dtcfCfg.preAllocCnt[dirIdx] * sizeof(FILEMNG_PhotoQueue), 1);
            if (g_ctx.photoCtx[dirIdx].list == TD_NULL) {
                FILEMNG_REPAIRER_Deinit();
                MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EINTER));
                return OT_FILEMNG_EINTER;
            }
            g_ctx.photoCtx[dirIdx].count = 0;
        }
    }
    return TD_SUCCESS;
}

static td_void FILEMNG_PreAllocPhotoDirDeInit(td_void)
{
    for (td_u32 dirIdx = 0; dirIdx < OT_FILEMNG_DTCF_MAX_PHOTO_DIR; dirIdx++) {
        if (g_ctx.dtcfCfg.preAllocCnt[dirIdx] > 0) {
            OT_APPCOMM_SAFE_FREE(g_ctx.photoCtx[dirIdx].list);
        }
    }
}

static td_s32 FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DtcfCfg *dtcfCfg)
{
    td_s32 ret;

    ret = FILEMNG_PreAllocPhotoDirInit(cfg, dtcfCfg);
    if (ret != TD_SUCCESS) {
        MLOGE("FILEMNG_PreAllocPhotoDirInit fail:0x%x\n", ret);
        return ret;
    }

    FILEMNG_SpaceMonitorCfg config;
    snprintf_truncated_s(config.mntPath, OT_APPCOMM_MAX_PATH_LEN, "%s", cfg->mntPath);
    config.warningStage = dtcfCfg->warningStage;
    config.guaranteedStage = dtcfCfg->guaranteedStage;
    config.sharePercent = dtcfCfg->sharePercent;
    config.interval = 0;
    config.maxCheckDelay = FILEMNG_CHECK_DELAY;
    config.cover = FILEMNG_DtcfCover;
    config.getRatioSpace = FILEMNG_GetRatioSpace;
    ret = FILEMNG_SPACEMONITOR_Create(&config);
    if (ret != TD_SUCCESS) {
        FILEMNG_PreAllocPhotoDirDeInit();
        MLOGE("FILEMNG_SPACEMONITOR_Create fail:0x%x\n", ret);
        return ret;
    }

    g_ctx.init = TD_TRUE;
    return TD_SUCCESS;
}

static td_s32 FILEMNG_Enable(td_void)
{
    td_s32 ret = FILEMNG_CheckPath(g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir);
    if (ret != TD_SUCCESS) {
        MLOGE("FILEMNG_CheckPath fail:0x%x\n", ret);
        return ret;
    }

    td_char rootPath[OT_APPCOMM_MAX_PATH_LEN];
    snprintf_truncated_s(rootPath, OT_APPCOMM_MAX_PATH_LEN, "%s%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir);
    ret = SS_DTCF_Init((const td_char *)rootPath, (const td_char(*)[OT_DIR_LEN_MAX])(g_ctx.dtcfCfg.dirNames));
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_Init fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }

    ret = FILEMNG_UpdateFileCnt();
    if (ret != TD_SUCCESS) {
        SS_DTCF_DeInit();
        return OT_FILEMNG_EINTER;
    }
    g_ctx.diskState = FILEMNG_DISK_STATE_SCAN_COMPLETED;
    /* scan scope */
    g_ctx.dirCnt = FILEMNG_GetMaxScanScope(g_ctx.dirs, DTCF_DIR_BUTT);
    g_ctx.maxDirCnt = g_ctx.dirCnt;
    FILEMNG_DebugInfo();
    return TD_SUCCESS;
}

static td_s32 FILEMNG_RemoveFile(const td_char *filePath)
{
    td_s32 ret;
    td_char filename[OT_APPCOMM_MAX_PATH_LEN];
    OT_DTCF_DIR_E dir;
    for (td_u32 i = 0; i < g_ctx.totalObjCnt; i++) {
        ret = SS_DTCF_GetFileByIndex(i, filename, OT_APPCOMM_MAX_PATH_LEN, &dir);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DTCF_GetFileByIndex fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }

        if (strncmp(filePath, filename, OT_APPCOMM_MAX_PATH_LEN) == 0) {
            td_u32 fileAmount;
            SS_DTCF_DelFileByIndex(i, &fileAmount);
            break;
        }
    }

    ret = SS_DTCF_GetFileDirType(filePath, &dir);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DTCF_GetFileDirType fail:0x%x\n", ret);
        return OT_FILEMNG_EINVAL;
    }

    if ((dir == DTCF_DIR_EMR_FRONT_SUB) || (dir == DTCF_DIR_NORM_FRONT_SUB) || (dir == DTCF_DIR_EMR_REAR_SUB) ||
        (dir == DTCF_DIR_NORM_REAR_SUB)) {
        return OT_FILEMNG_ENOTMAIN;
    } else if ((dir == DTCF_DIR_PHOTO_FRONT) || (dir == DTCF_DIR_PHOTO_REAR)) {
        ret = FILEMNG_RemovePhoto(filePath, dir);
    } else {
        ret = FILEMNG_RemoveRecord(filePath, dir);
    }
    return ret;
}

/* -------------------------external function interface------------------------- */
td_s32 SS_FILEMNG_RegisterEvent(td_void)
{
    td_s32 ret;
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SCAN_COMPLETED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SCAN_FAIL);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SPACE_FULL);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SPACE_ENOUGH);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_BEGIN);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_END);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_FAILED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_UNIDENTIFICATION);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DtcfCfg *dtcfCfg)
{
    td_s32 ret = FILEMNG_CheckInitCfg(cfg, dtcfCfg);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);
    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.init == TD_TRUE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGD("Already Initialized\n");
        return TD_SUCCESS;
    }
    ret = FILEMNG_Init(cfg, dtcfCfg);
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_Deinit(td_void)
{
    td_s32 ret;

    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGD("Not inited\n");
        return TD_SUCCESS;
    }

    if (g_ctx.diskState != FILEMNG_DISK_STATE_NOT_AVAILABLE) {
        FILEMNG_Disable();
    }
    td_u8 destroyTime = 0;
    do {
        ret = FILEMNG_SPACEMONITOR_Destroy();
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("FILEMNG_SPACEMONITOR_Destroy fail, ret = %d. \n", ret);
            SS_Usleep(500 * 1000);  /* 500 * 1000:means 500ms */
            OT_MUTEX_LOCK(g_ctx.mutex);
        } else {
            break;
        }
        destroyTime++;
    } while (destroyTime < 100);  /* 100 : max destroy times */
    if (g_ctx.commCfg.repairCfg.enable == TD_TRUE) {
        FILEMNG_REPAIRER_Deinit();
    }
    FILEMNG_PreAllocPhotoDirDeInit();

    g_ctx.init = TD_FALSE;
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SetDiskState(td_bool available)
{
    td_s32 ret;
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (((available == TD_TRUE) && (g_ctx.diskState != FILEMNG_DISK_STATE_NOT_AVAILABLE)) ||
        ((available == TD_FALSE) && (g_ctx.diskState == FILEMNG_DISK_STATE_NOT_AVAILABLE))) {
        /* disk available status not change,do nothing. */
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    } else {
        if (available) {
            ret = FILEMNG_Enable();
            if (ret != TD_SUCCESS) {
                OT_MUTEX_UNLOCK(g_ctx.mutex);
                return ret;
            }
        #ifdef SUPPORT_FILE_MARKER
            ret = FILEMNG_MARKER_Init(g_ctx.commCfg.mntPath);
            if (TD_SUCCESS != ret) {
                MLOGE("%s\n", FILEMNG_StrError(ret));
            }
        #endif
            if (g_ctx.commCfg.repairCfg.enable == TD_TRUE) {
                ret = FILEMNG_REPAIRER_Init(&g_ctx.commCfg.repairCfg);
            }
            if (ret != TD_SUCCESS) {
                MLOGE("%s\n", FILEMNG_StrError(ret));
                OT_MUTEX_UNLOCK(g_ctx.mutex);
                return ret;
            }
            sync();
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            OT_EVENT_S event;
            event.EventID =
                (OT_EVENT_ID)((ret == TD_SUCCESS) ? OT_EVENT_FILEMNG_SCAN_COMPLETED : OT_EVENT_FILEMNG_SCAN_FAIL);
            SS_EVTHUB_Publish(&event);
            return ret;
        } else {
            FILEMNG_Disable();
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return TD_SUCCESS;
        }
    }
}

td_s32 SS_FILEMNG_CheckDiskSpace(td_void)
{
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (g_ctx.diskState != FILEMNG_DISK_STATE_SCAN_COMPLETED) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTREADY));
        return OT_FILEMNG_ENOTREADY;
    }
    td_u64 realUsedSize;
    td_u32 movieSpace;
    td_u32 emrSpace;
    td_u32 photoSpace;
    FILEMNG_GetRatioSpace(&movieSpace, &emrSpace);
    FILEMNG_GetPhotoSpace(&photoSpace);
    realUsedSize = movieSpace + emrSpace + photoSpace;
    td_s32 ret = FILEMNG_SPACEMONITOR_JudgeStage(realUsedSize);
    if (ret != TD_SUCCESS) {
        MLOGE("%s\n", FILEMNG_StrError(ret));
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_AddFile(const td_char *filePath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    td_s32 ret = SS_PathIsDirectory(filePath);
    if (ret == 0) {
        OT_DTCF_DIR_E dir = DTCF_DIR_BUTT;
        ret = SS_DTCF_GetFileDirType(filePath, &dir);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("SS_DTCF_GetFileDirType fail:0x%x\n", ret);
            return OT_FILEMNG_EINVAL;
        }

        if ((dir == DTCF_DIR_EMR_FRONT_SUB) || (dir == DTCF_DIR_NORM_FRONT_SUB) || (dir == DTCF_DIR_PARK_FRONT_SUB) ||
            (dir == DTCF_DIR_EMR_REAR_SUB) || (dir == DTCF_DIR_NORM_REAR_SUB) || (dir == DTCF_DIR_PARK_REAR_SUB)) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return OT_FILEMNG_ENOTMAIN;
        }

        ret = FILEMNG_AddFile(filePath, dir);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("%s\n", FILEMNG_StrError(ret));
            return ret;
        }

        g_ctx.totalObjCnt = g_ctx.photoObjCnt + g_ctx.recObjCnt;
        FILEMNG_DebugInfo();
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
    return OT_FILEMNG_ELOST;
}

td_s32 SS_FILEMNG_RenameEmrFile(const td_char *filePath)
{
    td_s32 ret = 0;
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }
    ret = SS_PathIsDirectory(filePath);
    if (ret == 0) {
        OT_DTCF_DIR_E dir = DTCF_DIR_BUTT;
        ret = SS_DTCF_GetFileDirType(filePath, &dir);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("SS_DTCF_GetFileDirType fail:0x%x\n", ret);
            return OT_FILEMNG_EINVAL;
        }
        if ((dir == DTCF_DIR_NORM_FRONT) || (dir == DTCF_DIR_NORM_REAR)) {
            if (g_ctx.recObjCnt > 0) {
                FILEMNG_RenameSubEmrFile(filePath, dir);
                ret = FILEMNG_RenameMainEmrFile(filePath, dir);
                OT_MUTEX_UNLOCK(g_ctx.mutex);
                return ret;
            } else {
                OT_MUTEX_UNLOCK(g_ctx.mutex);
                MLOGE("file:%s was not added.\n", filePath);
                return OT_FILEMNG_EINTER;
            }
        } else if ((dir == DTCF_DIR_NORM_FRONT_SUB) || (dir == DTCF_DIR_NORM_REAR_SUB)) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return OT_FILEMNG_ENOTMAIN;
        } else {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("Only support move file from norm to emr.\n");
            return OT_FILEMNG_EINTER;
        }
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
    return OT_FILEMNG_ELOST;
}

td_s32 SS_FILEMNG_RemoveFile(const td_char *filePath)
{
    td_s32 ret;
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    td_s32 isDir = SS_PathIsDirectory(filePath);

    ret = FILEMNG_RemoveFile(filePath);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(ret));
        return ret;
    }
    sync();
    FILEMNG_DebugInfo();
    if (isDir == 0) {
    #ifdef SUPPORT_FILE_MARKER
        ret = FILEMNG_MARKER_CleanFlag(filePath);
        OT_APPCOMM_LOG_IF_FAIL(ret, "FILEMNG_MARKER cleanflag fail");
    #endif
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    } else {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
        return OT_FILEMNG_ELOST;
    }
}

#ifdef SUPPORT_FILE_MARKER
td_s32 SS_FILEMNG_MarkFile(const td_char *filepath, td_u8 flag)
{
    td_s32 ret = 0;
    OT_APPCOMM_RETURN_IF_PTR_NULL(filepath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (TD_FALSE == g_ctx.init) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    ret = SS_PathIsDirectory(filepath);
    if (ret != 0) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filepath);
        return OT_FILEMNG_ELOST;
    }

    if (flag == 0) {
        ret = FILEMNG_MARKER_CleanFlag(filepath);
        OT_APPCOMM_LOG_IF_FAIL(ret, "FILEMNG_MARKER cleanflag fail");
    } else {
        ret = FILEMNG_MARKER_SetFlag(filepath, flag);
        OT_APPCOMM_LOG_IF_FAIL(ret, "FILEMNG_MARKER setflag fail");
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}
#endif

/* check the directory is complete */
static td_s32 FILEMNG_CheckDirPathExist(td_void)
{
    td_bool pathIsExist = TD_TRUE;
    td_char rootPath[OT_APPCOMM_MAX_PATH_LEN];
    td_s32 ret;
    ret = sprintf_s(rootPath, OT_APPCOMM_MAX_PATH_LEN, "%s%s", g_ctx.commCfg.mntPath, g_ctx.dtcfCfg.rootDir);
    if (ret <= 0) {
        MLOGE("sprintf_s mntPath.rootDir fail, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }

    for (int i = 0; i < DTCF_DIR_BUTT; i++) {
        if (strlen(g_ctx.dtcfCfg.dirNames[i]) == 0) {
        continue;
        }
        td_char dirPath[OT_APPCOMM_MAX_PATH_LEN] = {0};
        ret = sprintf_s(dirPath, OT_APPCOMM_MAX_PATH_LEN, "%s/%s", rootPath, g_ctx.dtcfCfg.dirNames[i]);
        if (ret <= 0) {
            MLOGE("sprintf_s rootPath.dirName fail, ret:%d\n", ret);
            return OT_FILEMNG_EINTER;
        }
        ret = SS_PathIsDirectory(dirPath);
        if (ret == -1) {
            ret = mkdir(dirPath, OT_DTCF_DIR_MODE);
            if (ret < 0) {
                MLOGE("mkdir %s fail ret:%d\n", dirPath, ret);
                return OT_FILEMNG_EINTER;
            }
            pathIsExist = TD_FALSE;
        }
    }
    if (pathIsExist == TD_FALSE) {
        ret = FILEMNG_UpdateFileCnt();
        if (ret != TD_SUCCESS) {
        return OT_FILEMNG_EINTER;
        }
    }
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_GenerateFileName(OT_DTCF_FILE_TYPE_E type, OT_DTCF_DIR_E dir, td_bool preAlloc,
    OT_FILEMNG_FileObjNames *filename)
{
    if (g_ctx.totalObjCnt >= OT_FILEMNG_DTCF_FILE_AMOUNT_MAX) {
        MLOGE("file cnt is over the max file cnt:%d\n", OT_FILEMNG_DTCF_FILE_AMOUNT_MAX);
        return OT_FILEMNG_EINTER;
    }
    td_s32 ret = FILEMNG_CheckDirPathExist();
    OT_APPCOMM_RETURN_IF_PTR_NULL(filename, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(dir < DTCF_DIR_BUTT, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    (td_void)memset_s(filename, sizeof(OT_FILEMNG_FileObjNames), 0, sizeof(OT_FILEMNG_FileObjNames));
    if ((type == OT_DTCF_FILE_TYPE_MP4) || (type == OT_DTCF_FILE_TYPE_TS)) {
        ret = FILEMNG_GenerateRecordName(type, dir, filename);
    } else if ((type == OT_DTCF_FILE_TYPE_JPG) || (type == OT_DTCF_FILE_TYPE_DNG)) {
        if ((dir != DTCF_DIR_PHOTO_FRONT) && (dir != DTCF_DIR_PHOTO_REAR)) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("file type is jpg,but dir is not photo\n");
            return OT_FILEMNG_EINVAL;
        }

        ret = FILEMNG_GeneratePhotoName(type, dir, preAlloc, filename);
    } else {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s:enType\n", FILEMNG_StrError(OT_FILEMNG_EINVAL));
        return OT_FILEMNG_EINVAL;
    }

    if (ret != TD_SUCCESS) {
        MLOGE("%s\n", FILEMNG_StrError(ret));
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_Repair(td_void)
{
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    FILEMNG_REPAIRER_Repair();
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SetSearchScope(OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT], td_u32 dirCount, td_u32 *fileObjCnt)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(dirs, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileObjCnt, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(dirCount <= DTCF_DIR_BUTT, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (g_ctx.diskState == FILEMNG_DISK_STATE_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EBUSY));
        return OT_FILEMNG_EBUSY;
    }

    if (g_ctx.diskState == FILEMNG_DISK_STATE_NOT_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTREADY));
        return OT_FILEMNG_ENOTREADY;
    }

    td_u32 scopeDirCount = 0;
    OT_DTCF_DIR_E scopeDirs[DTCF_DIR_BUTT];
    for (td_u32 i = 0; (i < dirCount) && (scopeDirCount < DTCF_DIR_BUTT); i++) {
        if ((dirs[i] == DTCF_DIR_EMR_FRONT_SUB) || (dirs[i] == DTCF_DIR_NORM_FRONT_SUB) ||
            (dirs[i] == DTCF_DIR_PARK_FRONT_SUB) || (dirs[i] == DTCF_DIR_EMR_REAR_SUB) ||
            (dirs[i] == DTCF_DIR_NORM_REAR_SUB) || (dirs[i] == DTCF_DIR_PARK_REAR_SUB)) {
            MLOGD("Ignore substream directories.\n");
            continue;
        }
        scopeDirs[scopeDirCount] = dirs[i];
        scopeDirCount++;
    }
    if (SS_DTCF_Scan(scopeDirs, scopeDirCount, fileObjCnt) != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("SS_DTCF_Scan fail\n");
        return OT_FILEMNG_EINTER;
    }

    if (scopeDirCount <= g_ctx.maxDirCnt) {
        g_ctx.dirCnt = scopeDirCount;
        if (memcpy_s(g_ctx.dirs, sizeof(g_ctx.dirs), scopeDirs, scopeDirCount * sizeof(OT_DTCF_DIR_E)) == EOK) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return TD_SUCCESS;
        }
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EINVAL));
    return OT_FILEMNG_EINVAL;
}

td_s32 SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FileType type, td_u32 *fileObjCnt)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileObjCnt, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    *fileObjCnt = 0;
    if (g_ctx.diskState == FILEMNG_DISK_STATE_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EBUSY));
        return OT_FILEMNG_EBUSY;
    } else if (g_ctx.diskState == FILEMNG_DISK_STATE_SCAN_COMPLETED) {
        switch (type) {
            case OT_FILEMNG_FILE_TYPE_RECORD:
                *fileObjCnt = g_ctx.recObjCnt;
                break;
            case OT_FILEMNG_FILE_TYPE_PHOTO:
                *fileObjCnt = g_ctx.photoObjCnt;
                break;
            default:
                *fileObjCnt = g_ctx.totalObjCnt;
                break;
        }
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_GetFileByIndex(td_u32 fileIdx, td_char *filePath, td_u32 length)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (fileIdx >= g_ctx.totalObjCnt) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EINVAL));
        return OT_FILEMNG_EINVAL;
    }

    if (g_ctx.diskState != FILEMNG_DISK_STATE_SCAN_COMPLETED) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EBUSY));
        return OT_FILEMNG_EBUSY;
    }

    OT_DTCF_DIR_E dir;
    td_s32 ret = SS_DTCF_GetFileByIndex(fileIdx, filePath, length, &dir);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("SS_DTCF_GetFileByIndex fail:0x%x\n", ret);
        return OT_FILEMNG_EINVAL;
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_GetFileInfoByName(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileInfo, OT_FILEMNG_EINVAL);
    return FILEMNG_GetFileInfo(filePath, fileInfo);
}

