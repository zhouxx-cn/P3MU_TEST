/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: file manager repairer function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#include "filemng_repairer.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include "ss_mp4_format.h"
#include "eventhub.h"
#include "eventhub_events.h"
#include "ss_appcomm_util.h"


#define FILEMNG_REPAIRER_MAX_BACKUP_NUM 4
#define FILEMNG_REPAIRER_LAST_FILE_NAME ".LastFileName" /* This file will save the last video name recorded */
#ifdef CONFIG_RECORDMNG_MP4
static td_bool g_isParseExtraMdat = TD_FALSE;           /* Parse extra Mdat or not */
static OT_FILEMNG_RepairOperation g_opts = { TD_NULL, TD_NULL, TD_NULL, TD_NULL };

#ifndef SUPPORT_CUSTOM_BACKUP_FILE
static td_s32 REPAIRER_AddFileName(const td_char *filePath, td_void *argv)
{
    td_char backupFile[FILEMNG_REPAIRER_MAX_BACKUP_NUM][OT_APPCOMM_MAX_PATH_LEN] = {0};
    td_u32 backupCnt = 0;
    td_bool cover = TD_FALSE;
    td_char *lastFileName = (td_char *)argv;
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)lastFileName, path, PATH_MAX, TD_FALSE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", lastFileName);
        return TD_FAILURE;
    }
    FILE *fp = fopen(path, "ab+");
    if (fp == TD_NULL) {
        MLOGE("fopen[%s] Error:%d\n", path, errno);
        return OT_FILEMNG_EINTER;
    }
    (td_void)fseek(fp, 0L, SEEK_SET);
    while (fgets(backupFile[backupCnt], OT_APPCOMM_MAX_PATH_LEN, fp) != TD_NULL) {
        backupCnt++;
        if (backupCnt >= FILEMNG_REPAIRER_MAX_BACKUP_NUM) {
            cover = TD_TRUE;
            (td_void)fclose(fp);
            fp = fopen(path, "wb");
            if (fp == TD_NULL) {
                MLOGE("fopen[%s] Error:%d\n", path, errno);
                return OT_FILEMNG_EINTER;
            }
            break;
        }
    }
    if (cover == TD_TRUE) {
        (td_void)fseek(fp, 0L, SEEK_SET);
        for (td_s32 i = 1; i < FILEMNG_REPAIRER_MAX_BACKUP_NUM; i++) {
            if (fputs(backupFile[i], fp) < 0) {
                (td_void)fclose(fp);
                return TD_FAILURE;
            }
        }
    } else {
        (td_void)fseek(fp, 0L, SEEK_END);
    }
    if (fputs(filePath, fp) < 0) {
        (td_void)fclose(fp);
        return TD_FAILURE;
    }
    (td_void)fwrite("\n", 1, 1, fp);
    (td_void)fflush(fp);
    (td_void)fsync(fileno(fp));
    (td_void)fclose(fp);
    return TD_SUCCESS;
}

static td_s32 REPAIRER_GetFileName(td_u32 fileIndex, td_char *filePath, td_u32 maxFilePathLen, td_void *argv)
{
    td_s32 ret = 0;
    td_char *lastFileName = (td_char *)argv;
    td_u32 index = 0;
    td_char backupFile[OT_APPCOMM_MAX_PATH_LEN] = {0};
    /* get last file name */
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)lastFileName, path, PATH_MAX, TD_TRUE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", lastFileName);
        return TD_FAILURE;
    }
    FILE *fp = fopen((const td_char *)path, "rb");
    if (fp == TD_NULL) {
        MLOGE("fopen[%s] Error:%d, won't repair any file.\n", path, errno);
        return TD_FAILURE;
    }
    while (fgets(backupFile, OT_APPCOMM_MAX_PATH_LEN, fp) != TD_NULL) {
        if (index == fileIndex) {
            ret = fclose(fp);
            fp = TD_NULL;
            OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
            td_char *find = strchr(backupFile, '\n');
            if (find != TD_NULL) {
                *find = '\0';
            }
            snprintf_truncated_s(filePath, maxFilePathLen, "%s", backupFile);
            return TD_SUCCESS;
        }
        index++;
    }
    ret = fclose(fp);
    fp = TD_NULL;
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
    return TD_FAILURE;
}

static td_s32 REPAIRER_GetFileNameCnt(td_u32 *cnt, td_void *argv)
{
    td_s32 ret = 0;
    td_char *lastFileName = (td_char *)argv;
    td_char filePath[OT_APPCOMM_MAX_PATH_LEN] = {0};
    td_u32 fileNameCnt = 0;
    /* get last file name */
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)lastFileName, path, PATH_MAX, TD_TRUE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", lastFileName);
        return TD_FAILURE;
    }
    FILE *fp = fopen((const td_char *)path, "rb");
    if (fp == TD_NULL) {
        MLOGE("fopen[%s] Error:%d, won't repair any file.\n", path, errno);
        *cnt = 0;
        return TD_FAILURE;
    }
    while (fgets(filePath, OT_APPCOMM_MAX_PATH_LEN, fp) != TD_NULL) {
        fileNameCnt++;
    }
    ret = fclose(fp);
    fp = TD_NULL;
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
    *cnt = fileNameCnt;
    return TD_SUCCESS;
}
#endif

static td_s32 REPAIRER_CheckMP4(const td_char *filePath)
{
    TD_MW_PTR handle = TD_NULL;
    td_u64 duration = 0;
    OT_MP4_CONFIG_S cfg = {0};
    snprintf_truncated_s(cfg.aszFileName, OT_MP4_MAX_FILE_NAME, "%s", filePath);
    cfg.enConfigType = OT_MP4_CONFIG_DEMUXER;
    td_s32 ret = SS_MP4_Create(&handle, &cfg);
    if (ret != TD_SUCCESS) {
        return ret;
    }
    OT_MP4_FILE_INFO_S info;
    ret = SS_MP4_GetFileInfo(handle, &info);
    SS_MP4_Destroy(handle, &duration);
    return ret;
}
#endif
td_s32 FILEMNG_REPAIRER_Init(const OT_FILEMNG_RepairCfg *repairCfg)
{
#ifdef CONFIG_RECORDMNG_MP4
    OT_APPCOMM_RETURN_IF_PTR_NULL(repairCfg, OT_FILEMNG_EINVAL);
#ifdef SUPPORT_CUSTOM_BACKUP_FILE
    g_opts = repairCfg->operation;
#else
    td_char topPath[OT_APPCOMM_MAX_PATH_LEN] = {0};
    td_s32 ret = sprintf_s(topPath, OT_APPCOMM_MAX_PATH_LEN,
                           "%s%s", repairCfg->rootPath, repairCfg->topDirName);
    if (ret <= 0) {
        MLOGE("sprintf__s repairCfg->rootPath and repairCfg->topDirName failed, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    ret = SS_Mkdir((const td_char *)topPath, S_IRWXU | S_IRWXG | S_IRWXO);
    if (ret != TD_SUCCESS) {
        return OT_FILEMNG_EINTER;
    }
    static td_char lastFileName[OT_APPCOMM_MAX_PATH_LEN];
    ret = sprintf_s(lastFileName, OT_APPCOMM_MAX_PATH_LEN,
                    "%s/%s", topPath, FILEMNG_REPAIRER_LAST_FILE_NAME);
    if (ret <= 0) {
        MLOGE("sprintf_s topPath and FILEMNG_REPAIRER_LAST_FILE_NAME failed, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)lastFileName, path, PATH_MAX, TD_FALSE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", path);
        return TD_FAILURE;
    }
    FILE *fp = fopen(path, "a+");
    if (fp == TD_NULL) {
        MLOGE("fopen[%s] Error:%d\n", path, errno);
        return OT_FILEMNG_EINTER;
    }
    ret = fclose(fp);
    fp = TD_NULL;
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
    g_opts.addRepairFileName = REPAIRER_AddFileName;
    g_opts.getRepairFileName = REPAIRER_GetFileName;
    g_opts.getRepairFileCnt = REPAIRER_GetFileNameCnt;
    g_opts.argv = (td_void *)lastFileName;
#endif
    g_isParseExtraMdat = repairCfg->isParseExtraMdat;
#endif
    return TD_SUCCESS;
}

td_s32 FILEMNG_REPAIRER_Backup(const td_char *srcFilePath)
{
#ifdef CONFIG_RECORDMNG_MP4
    if (g_opts.addRepairFileName == TD_NULL) {
        MLOGE("addRepairFileName is null.\n");
        return OT_FILEMNG_EINTER;
    }
    td_s32 ret = g_opts.addRepairFileName(srcFilePath, g_opts.argv);
    if (ret != TD_SUCCESS) {
        MLOGE("addRepairFileName failed:%d.\n", ret);
        return ret;
    }
    MLOGD("Add %s to repair list success.\n", srcFilePath);
#endif
    return TD_SUCCESS;
}

td_s32 FILEMNG_REPAIRER_Repair(td_void)
{
#ifdef CONFIG_RECORDMNG_MP4
    td_char filePath[OT_APPCOMM_MAX_PATH_LEN] = {0};
    td_bool repairFlag = TD_FALSE;
    eventhub_event_t event;
    eventhub_event_init(&event, EVENTHUB_EV_FILEMNG_REPAIR_BEGIN);
    td_u32 repairFileListCnt = 0;
    OT_APPCOMM_RETURN_IF_PTR_NULL(g_opts.getRepairFileCnt, OT_FILEMNG_EINTER);
    OT_APPCOMM_RETURN_IF_PTR_NULL(g_opts.getRepairFileName, OT_FILEMNG_EINTER);
    td_s32 ret = g_opts.getRepairFileCnt(&repairFileListCnt, g_opts.argv);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "getRepairFileCnt");
    for (td_u32 fileIndex = 0; fileIndex < repairFileListCnt; fileIndex++) {
        /* get repair file name */
        ret = g_opts.getRepairFileName(fileIndex, filePath, OT_APPCOMM_MAX_PATH_LEN, g_opts.argv);
        OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "getRepairFileName");
        if (access((const td_char*)filePath, F_OK) != 0) {
            MLOGW("Won't repair. No this file:%s.\n", filePath);
            continue;
        }
        /* check whether need to be repaired */
        ret = REPAIRER_CheckMP4((const td_char *)filePath);
        if (ret == TD_SUCCESS) {
            MLOGD("%s does not need to be repaired or it has already been repaired\n", filePath);
        } else {
            MLOGD("%s needs to be repaired.\n", filePath);
            if (repairFlag == TD_FALSE) {
                event.event_id = EVENTHUB_EV_FILEMNG_REPAIR_BEGIN;
                eventhub_publish(&event);
                repairFlag = TD_TRUE;
            }
            ret = SS_MP4_RepairFile(filePath, g_isParseExtraMdat);
            if (ret != TD_SUCCESS) {
                event.event_id = EVENTHUB_EV_FILEMNG_REPAIR_FAILED;
                snprintf_truncated_s((char *)event.payload, EVENTHUB_PAYLOAD_MAX, "%s", filePath);
                event.payload_len = (uint32_t)strnlen((char *)event.payload, EVENTHUB_PAYLOAD_MAX);
                eventhub_publish(&event);
                continue;
            }
            MLOGI("%s has been repaired successfully.\n", filePath);
        }
    }
    if (repairFlag) {
        sync();
        event.event_id = EVENTHUB_EV_FILEMNG_REPAIR_END;
        eventhub_publish(&event);
    }
#endif
    return TD_SUCCESS;
}

td_void FILEMNG_REPAIRER_Deinit(td_void)
{
#ifdef CONFIG_RECORDMNG_MP4
    (td_void)memset_s(&g_opts, sizeof(g_opts), 0, sizeof(g_opts));
#endif
}

