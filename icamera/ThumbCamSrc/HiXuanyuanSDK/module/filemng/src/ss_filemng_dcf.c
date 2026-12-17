/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: DCF file manager function.
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#include "ss_filemng_dcf.h"
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include "ss_eventhub.h"
#include "ss_appcomm_util.h"
#include "filemng_repairer.h"
#include "filemng_spacemonitor.h"
#ifdef SUPPORT_FILE_MARKER
#include "filemng_marker.h"
#endif


typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    td_bool init;
    FILEMNG_DiskState diskState;
    OT_FILEMNG_CommCfg commCfg;
    OT_FILEMNG_DcfCfg dcfCfg;
    OT_DCF_WRAPPER_INDEX dcfIdx;
} FILEMNG_DcfCtx;

static FILEMNG_DcfCtx g_ctx = {
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .cond = PTHREAD_COND_INITIALIZER,
    .init = TD_FALSE,
};

/* -------------------------internal function interface------------------------- */
static td_void FILEMNG_ScanEvent(OT_DCF_WRAPPER_INDEX idx, OT_DCF_WRAPPER_SCAN_STATE_E state, td_s32 scanErrCode)
{
    if (state == OT_DCF_WRAPPER_SCAN_STATE_LAST_DIR_DONE) {
        MLOGD("The final directory scan done\n");
    } else if (state == OT_DCF_WRAPPER_SCAN_STATE_FIRST_DIR_DONE) {
        /* this signal corresponds to the wait in function SS_FILEMNG_SetDiskState. */
        OT_MUTEX_LOCK(g_ctx.mutex);
        OT_COND_SIGNAL(g_ctx.cond);
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGD("The first directory scan done\n");
    } else if (state == OT_DCF_WRAPPER_SCAN_STATE_ALL_DIR_DONE) {
        OT_MUTEX_LOCK(g_ctx.mutex);
        g_ctx.diskState = FILEMNG_DISK_STATE_SCAN_COMPLETED;
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGI("The whole directory scan done\n");
        OT_EVENT_S event;
        event.EventID = OT_EVENT_FILEMNG_SCAN_COMPLETED;
        SS_EVTHUB_Publish(&event);
    } else {
        /* this signal corresponds to the wait in function SS_FILEMNG_SetDiskState. */
        OT_MUTEX_LOCK(g_ctx.mutex);
        OT_COND_SIGNAL(g_ctx.cond);
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        OT_EVENT_S event;
        event.EventID = OT_EVENT_FILEMNG_SCAN_FAIL;
        SS_EVTHUB_Publish(&event);
        MLOGE("Scan failed:[0x%08X]\n", scanErrCode);
    }
    return;
}

static td_s32 FILEMNG_DelCurGrp(const OT_DCF_WRAPPER_GRP_S *grp, td_void *userData)
{
    OT_DCF_WRAPPER_OBJ_S obj;
    td_s32 ret = SS_DCF_WRAPPER_GetCurGrpFirstObj(g_ctx.dcfIdx, &obj);
#ifdef SUPPORT_FILE_MARKER
    if (ret == TD_SUCCESS) {
        FILEMNG_MARKER_CleanFlag(obj.aszFilePath[0]);
    }
#endif
    while (ret == TD_SUCCESS) {
        ret = SS_DCF_WRAPPER_GetCurGrpNextObj(g_ctx.dcfIdx, &obj);
#ifdef SUPPORT_FILE_MARKER
    if (ret == TD_SUCCESS) {
        FILEMNG_MARKER_CleanFlag(obj.aszFilePath[0]);
    }
#endif
    }
    ret = SS_DCF_WRAPPER_DelCurGrp(g_ctx.dcfIdx);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DCF_WRAPPER_DelCurGrp");
    return TD_SUCCESS;
}

static td_void FILEMNG_Disable(td_void)
{
    td_s32 ret = SS_DCF_WRAPPER_Destroy(g_ctx.dcfIdx);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_WRAPPER_Destroy fail:0x%x\n", ret);
    }

    g_ctx.diskState = FILEMNG_DISK_STATE_NOT_AVAILABLE;
    return;
}

static td_s32 FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DcfCfg *dcfCfg)
{
    td_s32 ret = SS_DCF_WRAPPER_Init();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_WRAPPER_Init fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }

    FILEMNG_SpaceMonitorCfg config;
    snprintf_truncated_s(config.mntPath, OT_APPCOMM_MAX_PATH_LEN, "%s", cfg->mntPath);
    config.warningStage = dcfCfg->warningStage;
    config.guaranteedStage = 0;
    config.interval = 0;
    config.maxCheckDelay = 0;
    config.cover = TD_NULL;
    ret = FILEMNG_SPACEMONITOR_Create(&config);
    if (ret != TD_SUCCESS) {
        SS_DCF_WRAPPER_DeInit();
        MLOGE("%s\n", FILEMNG_StrError(ret));
        return ret;
    }
    g_ctx.commCfg = *cfg;
    g_ctx.dcfCfg = *dcfCfg;
    g_ctx.diskState = FILEMNG_DISK_STATE_NOT_AVAILABLE;
    g_ctx.init = TD_TRUE;
    return TD_SUCCESS;
}

static td_s32 FILEMNG_Enable(td_void)
{
    td_s32 ret = FILEMNG_CheckPath(g_ctx.commCfg.mntPath, "DCIM");
    if (ret != TD_SUCCESS) {
        MLOGE("%s\n", FILEMNG_StrError(ret));
        return ret;
    }

    OT_DCF_WRAPPER_NAMERULE_CFG_S cfg;
    snprintf_truncated_s(cfg.aszRoot, OT_DCF_WRAPPER_MAX_ROOT_PATH_LENGTH, "%s", g_ctx.commCfg.mntPath);
    snprintf_truncated_s(cfg.aszDirFreeChar, OT_DCF_WRAPPER_DIR_FREE_CHAR_LENGTH, "%s", g_ctx.dcfCfg.dirFreeChar);
    cfg.u8ObjTypCnt = g_ctx.dcfCfg.objTypeCnt;

    for (td_u8 i = 0; i < g_ctx.dcfCfg.objTypeCnt && i <= OT_FILEMNG_MAX_DCFOBJ_TYPECNT; i++) {
        cfg.astObjTypTbl[i].u8FileCnt = g_ctx.dcfCfg.objCfgTbl[i].fileCnt;
        for (td_u8 j = 0; j < g_ctx.dcfCfg.objCfgTbl[i].fileCnt; j++) {
            snprintf_truncated_s(cfg.astObjTypTbl[i].astFileTbl[j].aszTypChar, OT_DCF_WRAPPER_FILE_FREE_CHAR_LENGTH,
                "%s", g_ctx.dcfCfg.objCfgTbl[i].fileFreeChar);
            snprintf_truncated_s(cfg.astObjTypTbl[i].astFileTbl[j].aszExtension, OT_DCF_WRAPPER_FILE_EXTENSION_LENGTH,
                "%s", g_ctx.dcfCfg.objCfgTbl[i].extension[j]);
        }
    }

    g_ctx.diskState = FILEMNG_DISK_STATE_AVAILABLE;
    ret = SS_DCF_WRAPPER_Create(FILEMNG_ScanEvent, &cfg, &g_ctx.dcfIdx);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_WRAPPER_Create fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    if (g_ctx.commCfg.repairCfg.enable == TD_TRUE) {
        ret = FILEMNG_REPAIRER_Init(&g_ctx.commCfg.repairCfg);
    }
    if (ret != TD_SUCCESS) {
        MLOGE("%s\n", FILEMNG_StrError(ret));
        return ret;
    }
#ifdef SUPPORT_FILE_MARKER
        ret = FILEMNG_MARKER_Init(g_ctx.commCfg.mntPath);
        if (ret != TD_SUCCESS) {
            MLOGE("%s\n", FILEMNG_StrError(ret));
            return ret;
        }
#endif
    sync();
    /* here wait for the first directory scan done before SS_FILEMNG_SetDiskState return. */
    OT_COND_WAIT(g_ctx.cond, g_ctx.mutex);
    return TD_SUCCESS;
}

static td_s32 FILEMNG_SrchLastObj(td_u32 start, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
                                  td_void *userData, td_char *objFileName)
{
    td_u8 i;
    OT_DCF_WRAPPER_GRP_S grp;
    OT_DCF_WRAPPER_OBJ_LIST_S objList;
    OT_FILEMNG_FileObj fileObjInfo;
    td_s32 ret = SS_DCF_WRAPPER_GetLastGrp(g_ctx.dcfIdx, &grp);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DCF_WRAPPER_GetLastGrp");
    OT_DCF_WRAPPER_OBJ_S obj;
    ret = SS_DCF_WRAPPER_GetCurGrpLastObj(g_ctx.dcfIdx, &obj);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DCF_WRAPPER_GetCurGrpLastObj");
    if (start == 0) {
        fileObjInfo.fileNames.fileCnt = obj.u8FileCnt;
        for (i = 0; i < obj.u8FileCnt && i < OT_FILEMNG_MAX_FILECNT_IN_OBJ; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s", obj.aszFilePath[i]);
        }
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        srchFileObjCB(&fileObjInfo, userData);
    } else {
        objList.apstObj = (OT_DCF_WRAPPER_OBJ_S *)SS_SafeMalloc(start * sizeof(OT_DCF_WRAPPER_OBJ_S), TD_TRUE);
        OT_APPCOMM_RETURN_IF_PTR_NULL(objList.apstObj, OT_FILEMNG_EINTER);
        ret = SS_DCF_WRAPPER_GetPrevObjList(g_ctx.dcfIdx, obj.aszFilePath[0], start, &objList);
        if (ret != TD_SUCCESS) {
            OT_APPCOMM_SAFE_FREE(objList.apstObj);
            MLOGE("SS_DCF_WRAPPER_GetPrevObjList fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        td_u32 objCnt = objList.u32ObjCnt;
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE(objCnt <= start && objCnt >= 1, OT_FILEMNG_EINTER, "objCnt is invalid");
        fileObjInfo.fileNames.fileCnt = objList.apstObj[objCnt - 1].u8FileCnt;
        for (i = 0; i < objList.apstObj[objCnt - 1].u8FileCnt; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s",
                objList.apstObj[objCnt - 1].aszFilePath[i]);
        }
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        snprintf_truncated_s(objFileName, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        srchFileObjCB(&fileObjInfo, userData);
        OT_APPCOMM_SAFE_FREE(objList.apstObj);
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_SrchFileObjsFwd(const td_char *objFileName, td_u32 fileObjNum,
                                      OT_FILEMNG_SearchFileObjFunc srchFileObjCB, td_void *userData)
{
    td_u8 i;
    OT_DCF_WRAPPER_OBJ_LIST_S objList;
    OT_FILEMNG_FileObj fileObjInfo;
    objList.apstObj = (OT_DCF_WRAPPER_OBJ_S *)SS_SafeMalloc((fileObjNum - 1) * sizeof(OT_DCF_WRAPPER_OBJ_S), TD_TRUE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(objList.apstObj, OT_FILEMNG_EINTER);
    td_s32 ret =
        SS_DCF_WRAPPER_GetPrevObjList(g_ctx.dcfIdx, objFileName, (fileObjNum - 1), &objList);
    if (ret != TD_SUCCESS) {
        OT_APPCOMM_SAFE_FREE(objList.apstObj);
        MLOGE("SS_DCF_WRAPPER_GetPrevObjList fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    td_u32 fileDcfObjCnt = 1;
    if (objList.u32ObjCnt >= fileObjNum || objList.u32ObjCnt < fileDcfObjCnt) {
        OT_APPCOMM_SAFE_FREE(objList.apstObj);
        MLOGE("objList.u32ObjCnt is invalid\n");
        return OT_FILEMNG_EINTER;
    }
    while ((fileDcfObjCnt - 1) < objList.u32ObjCnt) {
        fileObjInfo.fileNames.fileCnt = objList.apstObj[fileDcfObjCnt - 1].u8FileCnt;
        for (i = 0; i < objList.apstObj[fileDcfObjCnt - 1].u8FileCnt; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s",
                objList.apstObj[fileDcfObjCnt - 1].aszFilePath[i]);
        }
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        fileDcfObjCnt++;
        srchFileObjCB(&fileObjInfo, userData);
    }
    OT_APPCOMM_SAFE_FREE(objList.apstObj);
    return TD_SUCCESS;
}

static td_s32 FILEMNG_SrchFirstObj(td_u32 start, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
                                   td_void *userData, td_char *objFileName)
{
    OT_DCF_WRAPPER_GRP_S grp;
    OT_DCF_WRAPPER_OBJ_LIST_S objList;
    OT_FILEMNG_FileObj fileObjInfo;
    td_s32 ret = SS_DCF_WRAPPER_GetFirstGrp(g_ctx.dcfIdx, &grp);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DCF_WRAPPER_GetFirstGrp");
    OT_DCF_WRAPPER_OBJ_S obj;
    ret = SS_DCF_WRAPPER_GetCurGrpFirstObj(g_ctx.dcfIdx, &obj);
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "SS_DCF_WRAPPER_GetCurGrpFirstObj");
    if (start == 0) {
        fileObjInfo.fileNames.fileCnt = obj.u8FileCnt;
        for (td_u8 i = 0; i < obj.u8FileCnt; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s", obj.aszFilePath[i]);
        }
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        srchFileObjCB(&fileObjInfo, userData);
    } else {
        objList.apstObj = (OT_DCF_WRAPPER_OBJ_S *)SS_SafeMalloc(start * sizeof(OT_DCF_WRAPPER_OBJ_S), TD_TRUE);
        OT_APPCOMM_RETURN_IF_PTR_NULL(objList.apstObj, OT_FILEMNG_EINTER);
        ret = SS_DCF_WRAPPER_GetNextObjList(g_ctx.dcfIdx, obj.aszFilePath[0], start, &objList);
        if (ret != TD_SUCCESS) {
            OT_APPCOMM_SAFE_FREE(objList.apstObj);
            MLOGE("SS_DCF_WRAPPER_GetNextObjList fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        td_u32 u32ObjCnt = objList.u32ObjCnt;
        OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE(u32ObjCnt <= start && u32ObjCnt >= 1,
                                                OT_FILEMNG_EINTER, "objCnt is invalid");
        fileObjInfo.fileNames.fileCnt = objList.apstObj[u32ObjCnt - 1].u8FileCnt;
        for (td_u8 i = 0; i < objList.apstObj[u32ObjCnt - 1].u8FileCnt; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s",
                objList.apstObj[u32ObjCnt - 1].aszFilePath[i]);
        }
        snprintf_truncated_s(objFileName, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        srchFileObjCB(&fileObjInfo, userData);
        OT_APPCOMM_SAFE_FREE(objList.apstObj);
    }
    return TD_SUCCESS;
}

static td_s32 FILEMNG_SrchFileObjsBwd(const td_char *objFileName, td_u32 fileObjNum,
                                      OT_FILEMNG_SearchFileObjFunc srchFileObjCB, td_void *userData)
{
    td_u8 i;
    OT_DCF_WRAPPER_OBJ_LIST_S objList;
    OT_FILEMNG_FileObj fileObjInfo;
    objList.apstObj = (OT_DCF_WRAPPER_OBJ_S *)SS_SafeMalloc((fileObjNum - 1) * sizeof(OT_DCF_WRAPPER_OBJ_S), TD_TRUE);
    OT_APPCOMM_RETURN_IF_PTR_NULL(objList.apstObj, OT_FILEMNG_EINTER);
    td_s32 ret =
        SS_DCF_WRAPPER_GetNextObjList(g_ctx.dcfIdx, objFileName, (fileObjNum - 1), &objList);
    if (ret != TD_SUCCESS) {
        OT_APPCOMM_SAFE_FREE(objList.apstObj);
        MLOGE("SS_DCF_WRAPPER_GetNextObjList fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    td_u32 fileObjCnt = 1;
    while ((fileObjCnt - 1) < objList.u32ObjCnt) {
        fileObjInfo.fileNames.fileCnt = objList.apstObj[fileObjCnt - 1].u8FileCnt;
        for (i = 0; i < objList.apstObj[fileObjCnt - 1].u8FileCnt; i++) {
            snprintf_truncated_s(fileObjInfo.fileNames.filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s",
                objList.apstObj[fileObjCnt - 1].aszFilePath[i]);
        }
        snprintf_truncated_s(fileObjInfo.basicFile.absPath, OT_APPCOMM_MAX_PATH_LEN, "%s",
            fileObjInfo.fileNames.filename[0]);
        SS_FILEMNG_GetFileInfoByName(fileObjInfo.basicFile.absPath, &fileObjInfo.basicFile);
        fileObjCnt++;
        srchFileObjCB(&fileObjInfo, userData);
    }
    OT_APPCOMM_SAFE_FREE(objList.apstObj);
    return TD_SUCCESS;
}

/* -------------------------external function interface------------------------- */
td_s32 SS_FILEMNG_RegisterEvent(td_void)
{
    td_s32 ret;
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SCAN_COMPLETED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SCAN_FAIL);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_BEGIN);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_END);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_REPAIR_FAILED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SPACE_FULL);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_SPACE_ENOUGH);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    ret = SS_EVTHUB_Register(OT_EVENT_FILEMNG_UNIDENTIFICATION);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER);
    return TD_SUCCESS;
}

static td_s32 FILEMNG_CheckInitCommCfg(const OT_FILEMNG_CommCfg *cfg)
{
    if (strnlen(cfg->mntPath, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN) {
        MLOGE("cfg->mntPath length[%zu] invalid\n", strnlen(cfg->mntPath, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }
    if (SS_PathIsDirectory(cfg->mntPath) != 1) {
        MLOGE("cfg->mntPath[%s] is not directory\n", cfg->mntPath);
        return OT_FILEMNG_ENOTREADY;
    }
#ifndef SUPPORT_CUSTOM_BACKUP_FILE
    if ((strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN) == 0) ||
        (strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN)) {
        MLOGE("cfg->repairCfg.rootPath length[%zu] invalid\n",
              strnlen(cfg->repairCfg.rootPath, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }

    if ((strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN) == 0) ||
        (strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN) >= OT_APPCOMM_MAX_PATH_LEN)) {
        MLOGE("cfg->repairCfg.topDirName length[%zu] invalid\n",
              strnlen(cfg->repairCfg.topDirName, OT_APPCOMM_MAX_PATH_LEN));
        return OT_FILEMNG_EINVAL;
    }

    if (strstr(cfg->repairCfg.topDirName, "/") != TD_NULL) {
        MLOGE("cfg->repairCfg.topDirName[%s] contain '/'\n", cfg->repairCfg.topDirName);
        return OT_FILEMNG_EINVAL;
    }
#endif
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DcfCfg *dcfCfg)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(cfg, OT_FILEMNG_EINVAL);
    td_s32 ret = FILEMNG_CheckInitCommCfg(cfg);
    OT_APPCOMM_RETURN_IF_FAIL(ret, ret);

    OT_APPCOMM_RETURN_IF_PTR_NULL(dcfCfg, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(dcfCfg->objTypeCnt <= OT_DCF_WRAPPER_MAX_OBJ_TYPE_CNT, OT_FILEMNG_EINVAL);

    for (td_u8 i = 0; i < dcfCfg->objTypeCnt; i++) {
        OT_APPCOMM_RETURN_IF_EXPR_FALSE(dcfCfg->objCfgTbl[i].fileCnt <= OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ,
            OT_FILEMNG_EINVAL);
    }

    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_TRUE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGD("Already Initialized\n");
        return TD_SUCCESS;
    }

    ret = FILEMNG_Init(cfg, dcfCfg);
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_Deinit(td_void)
{
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (g_ctx.diskState != FILEMNG_DISK_STATE_NOT_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        FILEMNG_Disable();
        OT_MUTEX_LOCK(g_ctx.mutex);
    }
    td_s32 ret = 0;
    td_u8 destroyTime = 0;
    do {
        destroyTime++;
        ret = FILEMNG_SPACEMONITOR_Destroy();
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("FILEMNG_SPACEMONITOR_Destroy failed, ret = %d. \n", ret);
            SS_Usleep(500 * 1000);  /* 500 * 1000: means 500ms */
            OT_MUTEX_LOCK(g_ctx.mutex);
        } else {
            break;
        }
    } while (destroyTime < 100);  /* 100 : means max destroy times-100 */

    if (g_ctx.commCfg.repairCfg.enable == TD_TRUE) {
        FILEMNG_REPAIRER_Deinit();
    }

    ret = SS_DCF_WRAPPER_DeInit();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_WRAPPER_DeInit fail:0x%x\n", ret);
    }

    g_ctx.init = TD_FALSE;
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SetDiskState(td_bool available)
{
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }
    if (((available == TD_FALSE) && (g_ctx.diskState == FILEMNG_DISK_STATE_NOT_AVAILABLE)) ||
        ((available == TD_TRUE) && (g_ctx.diskState != FILEMNG_DISK_STATE_NOT_AVAILABLE))) {
        /* disk available status not change,do nothing. */
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    } else {
        if (available) {
            td_s32 ret = FILEMNG_Enable();
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return ret;
        } else {
            FILEMNG_Disable();
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return TD_SUCCESS;
        }
    }
}

td_s32 FILEMNG_CheckgDcfCtx(td_void)
{
    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }
    if (g_ctx.diskState == FILEMNG_DISK_STATE_NOT_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTREADY));
        return OT_FILEMNG_ENOTREADY;
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_CheckDiskSpace(td_void)
{
    td_s32 ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);
    td_char rootPath[OT_APPCOMM_MAX_PATH_LEN];
    snprintf_truncated_s(rootPath, OT_APPCOMM_MAX_PATH_LEN, "%s%s", g_ctx.commCfg.mntPath, "DCIM");
    td_u64 realUsedSize = 0;
    SS_Du((const td_char *)rootPath, &realUsedSize);
    realUsedSize = realUsedSize >> 10; /* right shift 10: KBytes to MBytes */
    ret = FILEMNG_SPACEMONITOR_JudgeStage(realUsedSize);
    if (ret != TD_SUCCESS) {
        MLOGE("%s\n", FILEMNG_StrError(ret));
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_AddFile(const td_char *filePath)
{
    td_s32 ret;
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    ret = SS_PathIsDirectory(filePath);
    if (ret == 0) {
        ret = SS_DCF_WRAPPER_AddObj(g_ctx.dcfIdx, filePath);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            if (ret == OT_ERR_DCF_WRAPPER_OBJ_ALREADY_EXIST) {
                return OT_FILEMNG_EEXIST;
            } else if (ret == OT_ERR_DCF_WRAPPER_NOT_MAIN_FILE) {
                return OT_FILEMNG_ENOTMAIN;
            }

            MLOGE("OT_DCF_WRAPPER_AddObj fail:0x%x\n", ret);
            return OT_FILEMNG_EINVAL;
        } else {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            return TD_SUCCESS;
        }
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
    return OT_FILEMNG_ELOST;
}

td_s32 SS_FILEMNG_RemoveFile(const td_char *filePath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    td_s32 isDir = SS_PathIsDirectory(filePath);
    td_s32 ret = SS_DCF_WRAPPER_DelObj(g_ctx.dcfIdx, filePath);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        if (ret == OT_ERR_DCF_WRAPPER_NOT_MAIN_FILE) {
            return OT_FILEMNG_ENOTMAIN;
        }
        MLOGE("OT_DCF_WRAPPER_DelObj fail:0x%x\n", ret);
        return OT_FILEMNG_EINVAL;
    }

    if (isDir == 0) {
#ifdef SUPPORT_FILE_MARKER
        FILEMNG_MARKER_CleanFlag(filePath);
#endif
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    } else {
        MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filePath);
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return OT_FILEMNG_ELOST;
    }
}

#ifdef SUPPORT_FILE_MARKER
td_s32 SS_FILEMNG_MarkFile(const td_char *filepath, td_u8 flag)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filepath, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (TD_FALSE == g_ctx.init) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    td_s32 ret = SS_PathIsDirectory(filepath);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s:%s\n", FILEMNG_StrError(OT_FILEMNG_ELOST), filepath);
        return OT_FILEMNG_ELOST;
    }

    if (flag == 0) {
        ret = FILEMNG_MARKER_CleanFlag(filepath);
    } else {
        ret = FILEMNG_MARKER_SetFlag(filepath, flag);
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}
#endif

td_s32 SS_FILEMNG_GenerateFileName(td_u8 objCfgIdx, td_bool newGrp, OT_FILEMNG_FileObjNames *filename)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filename, OT_FILEMNG_EINVAL);
    if (objCfgIdx >= g_ctx.dcfCfg.objTypeCnt) {
        MLOGE("objCfgIdx:%d is invalid", objCfgIdx);
        return OT_FILEMNG_EINVAL;
    }
    td_s32 ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);
    OT_DCF_WRAPPER_OBJ_S obj;
    ret = SS_DCF_WRAPPER_GetNewFilePaths(g_ctx.dcfIdx, newGrp, objCfgIdx, &obj);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("OT_DCF_WRAPPER_GetNewFilePaths fail:0x%x\n", ret);
        if (ret == OT_ERR_DCF_WRAPPER_NOT_ENOUGH_DIR) {
            return OT_FILEMNG_ENORES;
        }
        return OT_FILEMNG_EINVAL;
    } else {
        sync();
        for (td_u8 i = 0; i < obj.u8FileCnt; i++) {
            snprintf_truncated_s(filename->filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s", obj.aszFilePath[i]);
            if ((g_ctx.dcfCfg.objCfgTbl[objCfgIdx].isNeedRepair[i] == TD_TRUE) &&
                (g_ctx.commCfg.repairCfg.enable == TD_TRUE)) {
                FILEMNG_REPAIRER_Backup(filename->filename[i]);
            }
        }

        filename->fileCnt = obj.u8FileCnt;
        FILEMNG_SPACEMONITOR_CheckSpace();
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return TD_SUCCESS;
    }
}

td_s32 SS_FILEMNG_Repair(td_void)
{
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    td_s32 ret = FILEMNG_REPAIRER_Repair();
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("FILEMNG_REPAIRER_Repair fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 FILEMNG_CheckSrchGrpsStart(td_u32 start)
{
    td_u32 grpCnt;
    td_s32 ret = SS_FILEMNG_GetGrpCnt(&grpCnt);
    if (ret != TD_SUCCESS) {
        MLOGE("get group count failed, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    if (start >= grpCnt) {
        MLOGE("invalid argument:start:%u, there are only %u fileobjs", start, grpCnt);
        return OT_FILEMNG_EINVAL;
    }
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SrchGrpsFwd(td_u32 start, td_u32 grpNum, OT_FILEMNG_SearchGroupFunc srchGrpCB, td_void *userData)
{
    td_s32 ret = FILEMNG_CheckSrchGrpsStart(start);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    OT_APPCOMM_RETURN_IF_PTR_NULL(srchGrpCB, OT_FILEMNG_EINVAL);
    ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    td_u32 grpCnt = 0;
    OT_MUTEX_LOCK(g_ctx.mutex);
    OT_DCF_WRAPPER_GRP_S grp;
    ret = SS_DCF_WRAPPER_GetLastGrp(g_ctx.dcfIdx, &grp);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("SS_DCF_WRAPPER_GetLastGrp fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    if (start == 0) {
        grpCnt++;
        srchGrpCB(&grp, userData);
    } else {
        ret = SS_DCF_WRAPPER_GetPrevGrp(g_ctx.dcfIdx, start, &grp);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("OT_DCF_WRAPPER_GetPrevGrp fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        grpCnt++;
        srchGrpCB(&grp, userData);
    }
    while (grpCnt < grpNum) {
        ret = SS_DCF_WRAPPER_GetPrevGrp(g_ctx.dcfIdx, 1, &grp);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            if (ret == OT_ERR_DCF_WRAPPER_NO_PREV) {
                return TD_SUCCESS;
            }
            MLOGE("OT_DCF_WRAPPER_GetPrevGrp fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        grpCnt++;
        srchGrpCB(&grp, userData);
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SrchGrpsBwd(td_u32 start, td_u32 grpNum, OT_FILEMNG_SearchGroupFunc srchGrpCB, td_void *userData)
{
    td_s32 ret = FILEMNG_CheckSrchGrpsStart(start);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    td_u32 grpCnt = 0;
    OT_APPCOMM_RETURN_IF_PTR_NULL(srchGrpCB, OT_FILEMNG_EINVAL);
    ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);
    OT_DCF_WRAPPER_GRP_S grp;
    ret = SS_DCF_WRAPPER_GetFirstGrp(g_ctx.dcfIdx, &grp);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("SS_DCF_WRAPPER_GetFirstGrp fail:0x%x\n", ret);
        return OT_FILEMNG_EINTER;
    }
    if (start == 0) {
        grpCnt++;
        srchGrpCB(&grp, userData);
    } else {
        ret = SS_DCF_WRAPPER_GetNextGrp(g_ctx.dcfIdx, start, &grp);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("OT_DCF_WRAPPER_GetNextGrp fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        grpCnt++;
        srchGrpCB(&grp, userData);
    }
    while (grpCnt < grpNum) {
        ret = SS_DCF_WRAPPER_GetNextGrp(g_ctx.dcfIdx, 1, &grp);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            if (ret == OT_ERR_DCF_WRAPPER_NO_NEXT) {
                return TD_SUCCESS;
            }
            MLOGE("OT_DCF_WRAPPER_GetNextGrp fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
        grpCnt++;
        srchGrpCB(&grp, userData);
    }
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 FILEMNG_CheckSrchObjStart(td_u32 start)
{
    td_u32 fileObjCnt;
    td_s32 ret = SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FILE_TYPE_BUTT, &fileObjCnt);
    if (ret != TD_SUCCESS) {
        MLOGE("get fileobj count failed, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    if (start >= fileObjCnt) {
        MLOGE("invalid argument:start:%u, there are only %u fileobjs", start, fileObjCnt);
        return OT_FILEMNG_EINVAL;
    }
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_SrchFileObjsFwd(td_u32 start, td_u32 fileObjNum, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
    td_void *userData)
{
    td_char objFileName[OT_APPCOMM_MAX_PATH_LEN] = {0};
    td_s32 ret = FILEMNG_CheckSrchObjStart(start);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    OT_APPCOMM_RETURN_IF_PTR_NULL(srchFileObjCB, OT_FILEMNG_EINVAL);
    ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);
    ret = FILEMNG_SrchLastObj(start, srchFileObjCB, userData, objFileName);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return ret;
    }

    td_u32 fileObjCnt = 0;
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    ret = SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FILE_TYPE_BUTT, &fileObjCnt);
    if (ret != TD_SUCCESS) {
        MLOGE("get fileobj count failed, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }

    if (start == fileObjCnt - 1) {
        return TD_SUCCESS;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (fileObjNum > 1) {
        ret = FILEMNG_SrchFileObjsFwd(objFileName, fileObjNum, srchFileObjCB, userData);
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_SrchFileObjsBwd(td_u32 start, td_u32 fileObjNum, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
    td_void *userData)
{
    td_s32 ret = FILEMNG_CheckSrchObjStart(start);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    OT_APPCOMM_RETURN_IF_PTR_NULL(srchFileObjCB, OT_FILEMNG_EINVAL);
    ret = FILEMNG_CheckgDcfCtx();
    if (ret != TD_SUCCESS) {
        MLOGE("SS_DCF_CheckDcfCtx fail:0x%x\n", ret);
        return ret;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);

    td_char objFileName[OT_APPCOMM_MAX_PATH_LEN] = {0};
    ret = FILEMNG_SrchFirstObj(start, srchFileObjCB, userData, objFileName);
    if (ret != TD_SUCCESS) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        return ret;
    }

    td_u32 fileObjCnt = 0;
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    ret = SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FILE_TYPE_BUTT, &fileObjCnt);
    if (ret != TD_SUCCESS) {
        MLOGE("get fileobj count failed, ret:[%d]\n", ret);
        return OT_FILEMNG_EINTER;
    }

    if (start == fileObjCnt - 1) {
        return TD_SUCCESS;
    }
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (fileObjNum > 1) {
        ret = FILEMNG_SrchFileObjsBwd(objFileName, fileObjNum, srchFileObjCB, userData);
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return ret;
}

td_s32 SS_FILEMNG_DelGrpsFwd(td_u32 start, td_u32 grpNum)
{
    return SS_FILEMNG_SrchGrpsFwd(start, grpNum, FILEMNG_DelCurGrp, TD_NULL);
}

td_s32 SS_FILEMNG_DelGrpsBwd(td_u32 start, td_u32 grpNum)
{
    return SS_FILEMNG_SrchGrpsBwd(start, grpNum, FILEMNG_DelCurGrp, TD_NULL);
}

td_s32 SS_FILEMNG_GetObjFilenames(td_u32 fileIdx, OT_FILEMNG_FileObjNames *fileNames)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileNames, OT_FILEMNG_EINVAL);

    if (g_ctx.init == TD_FALSE) {
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    if (g_ctx.diskState == FILEMNG_DISK_STATE_NOT_AVAILABLE) {
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTREADY));
        return OT_FILEMNG_ENOTREADY;
    } else {
        OT_DCF_WRAPPER_OBJ_S obj;
        td_s32 ret = SS_DCF_WRAPPER_GetCurGrpFirstObj(g_ctx.dcfIdx, &obj);
        if (ret != TD_SUCCESS) {
            MLOGE("SS_DCF_WRAPPER_GetCurGrpFirstObj fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }

        if (fileIdx > 0) {
            for (td_u32 i = 0; i < fileIdx; i++) {
                ret = SS_DCF_WRAPPER_GetCurGrpNextObj(g_ctx.dcfIdx, &obj);
                OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINVAL, "SS_DCF_WRAPPER_GetCurGrpNextObj");
            }
        }

        fileNames->fileCnt = obj.u8FileCnt;

        for (td_u8 i = 0; i < obj.u8FileCnt; i++) {
            snprintf_truncated_s(fileNames->filename[i], OT_APPCOMM_MAX_PATH_LEN, "%s", obj.aszFilePath[i]);
        }
    }

    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_GetGrpCnt(td_u32 *grpCnt)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(grpCnt, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);

    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }

    *grpCnt = 0;

    if (g_ctx.diskState == FILEMNG_DISK_STATE_AVAILABLE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EBUSY));
        return OT_FILEMNG_EBUSY;
    } else if (g_ctx.diskState == FILEMNG_DISK_STATE_SCAN_COMPLETED) {
        td_s32 ret = SS_DCF_WRAPPER_GetTotalGrpCnt(g_ctx.dcfIdx, grpCnt);
        if (ret != TD_SUCCESS) {
            OT_MUTEX_UNLOCK(g_ctx.mutex);
            MLOGE("OT_DCF_WRAPPER_GetTotalGrpCnt fail:0x%x\n", ret);
            return OT_FILEMNG_EINTER;
        }
    }

    OT_MUTEX_UNLOCK(g_ctx.mutex);
    MLOGD("TotalGrpCnt %d \n", *grpCnt);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FileType type, td_u32 *fileObjCnt)
{
    td_s32 ret;
    td_u32 recObjCnt = 0;
    td_u32 photoObjCnt = 0;
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileObjCnt, OT_FILEMNG_EINVAL);
    OT_MUTEX_LOCK(g_ctx.mutex);
    if (g_ctx.init == TD_FALSE) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_ENOTINIT));
        return OT_FILEMNG_ENOTINIT;
    }
    *fileObjCnt = 0;
    if (g_ctx.diskState != FILEMNG_DISK_STATE_SCAN_COMPLETED) {
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        if (g_ctx.diskState == FILEMNG_DISK_STATE_AVAILABLE) {
            MLOGE("%s\n", FILEMNG_StrError(OT_FILEMNG_EBUSY));
            return OT_FILEMNG_EBUSY;
        }
        return TD_SUCCESS;
    }
    if ((type != OT_FILEMNG_FILE_TYPE_RECORD) && (type != OT_FILEMNG_FILE_TYPE_PHOTO)) {
        ret = SS_DCF_WRAPPER_GetTotalObjCnt(g_ctx.dcfIdx, fileObjCnt);
        OT_MUTEX_UNLOCK(g_ctx.mutex);
        OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, OT_FILEMNG_EINTER, "OT_DCF_WRAPPER_GetTotalObjCnt");
        MLOGD("TotalFileObjCount %d\n", *fileObjCnt);
        return TD_SUCCESS;
    }
    for (td_u8 i = 0; i < g_ctx.dcfCfg.objTypeCnt; i++) {
        td_u32 cnt = 0;
        ret = SS_DCF_WRAPPER_GetObjCnt(g_ctx.dcfIdx, i, &cnt);
        if (ret == TD_SUCCESS) {
            MLOGD("ObjTypIndex = %d,count = %d\n", i, cnt);
            if (g_ctx.dcfCfg.objCfgTbl[i].type == OT_FILEMNG_FILE_TYPE_RECORD) {
                recObjCnt += cnt;
            } else if (g_ctx.dcfCfg.objCfgTbl[i].type == OT_FILEMNG_FILE_TYPE_PHOTO) {
                photoObjCnt += cnt;
            }
        } else {
            MLOGE("OT_DCF_WRAPPER_GetObjCnt fail:0x%x\n", ret);
        }
    }
    *fileObjCnt = (type == OT_FILEMNG_FILE_TYPE_RECORD) ? recObjCnt : photoObjCnt;
    MLOGD("TotalFileObjCount %d(record:%d+photo:%d)\n", (recObjCnt + photoObjCnt), recObjCnt, photoObjCnt);
    OT_MUTEX_UNLOCK(g_ctx.mutex);
    return TD_SUCCESS;
}

td_s32 SS_FILEMNG_GetFileInfoByName(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(filePath, OT_FILEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(fileInfo, OT_FILEMNG_EINVAL);
    return FILEMNG_GetFileInfo(filePath, fileInfo);
}

