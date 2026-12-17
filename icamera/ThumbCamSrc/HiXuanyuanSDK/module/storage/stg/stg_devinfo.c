/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2026. All rights reserved.
 */
#include "stg_devinfo.h"

#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/prctl.h>
#include "securec.h"
#include "ot_mw_type.h"
#include "ss_log.h"
#include "stg_common.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */

#if (!defined(__OHOS__))
#define DEV_CID_PROC_PATH_TOP    "/sys/block/mmcblk"
#define DEV_CID_PROC_PATH_BOTTOM "/device/cid"
#endif
#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
#define DEVI_MCI_PROC_PATH "/proc/mmc"
#else
#define DEVI_MCI_PROC_PATH "/proc/mci/mci_info"
#endif
#define STG_DEVINFO_MCI           "MCI"

#define DEV_PROC_LINE_LEN       64

#define STG_DEVINFO_PORT_INVALID    "invalid"
#if defined(__OHOS__)
#define STG_DEVINFO_STATE_UNPLUGGED "unplugged_disconnected"
#define STG_DEVINFO_STATE_CONNECTING "plugged_disconnected"
#define STG_DEVINFO_STATE_CONNECTED  "plugged_connected"
#define STG_DEVINFO_STATE_INIT_FAILED "plugged_init_failed"
#else

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
#define STG_DEVINFO_STATE_UNPLUGGED ":unplugged"
#define STG_DEVINFO_STATE_CONNECTING "pluged_disconnected"
#define STG_DEVINFO_STATE_CONNECTED  ":plugged"
#define STG_DEVINFO_STATE_INIT_FAILED "pluged_init_failed"
#else
#define STG_DEVINFO_STATE_CONNECTING "pluged_disconnected"
#define STG_DEVINFO_STATE_UNPLUGGED "unplugged"
#define STG_DEVINFO_STATE_CONNECTED  "pluged_connected"
#define STG_DEVINFO_STATE_INIT_FAILED "pluged_init_failed"
#endif
#endif

#define STG_DEVINFO_HS  "HS"
#define STG_DEVINFO_UHS "UHS"

#define STG_DEVINFO_UHS_SDR12  "SDR12"
#define STG_DEVINFO_UHS_SDR25  "SDR25"
#define STG_DEVINFO_UHS_SDR50  "SDR50"
#define STG_DEVINFO_UHS_DDR50  "DDR50"
#define STG_DEVINFO_UHS_SDR104 "SDR104"
#define STG_DEVINFO_UHS_DDR200 "DDR200"

#define STG_DEVINFO_SPEED_GRADE_LOW  "Less than 10MB/sec(0h)"
#define STG_DEVINFO_SPEED_GRADE_HIGH "10MB/sec and above(1h)"

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
#define STG_DEVINFO_SPEED_CLASS_10 "10"
#define STG_DEVINFO_SPEED_CLASS_6  "6"
#define STG_DEVINFO_SPEED_CLASS_4  "4"
#define STG_DEVINFO_SPEED_CLASS_2  "2"
#else
#define STG_DEVINFO_SPEED_CLASS_10 "Class 10"
#define STG_DEVINFO_SPEED_CLASS_6  "Class 6"
#define STG_DEVINFO_SPEED_CLASS_4  "Class 4"
#define STG_DEVINFO_SPEED_CLASS_2  "Class 2"
#endif

static pthread_mutex_t g_readMciInfoLock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    TD_U32 curErrorCnt;
    TD_U32 errCountThr;
    pthread_mutex_t devMciProcLock;
    TD_CHAR devPort[DEV_PROC_LINE_LEN];
#if (!defined(__OHOS__))
    TD_CHAR devCidProcPath[PATH_MAX + 1];
#endif
    TD_CHAR devMciProcPath[PATH_MAX + 1];
    TD_CHAR partionPath[OT_STORAGE_PATH_LEN_MAX];
} DevInfoCtx;

typedef struct {
    StgDevState devState;
    TD_CHAR workMode[DEV_PROC_LINE_LEN];
    TD_CHAR speedClass[DEV_PROC_LINE_LEN];
    TD_CHAR speedGrade[DEV_PROC_LINE_LEN];
    TD_CHAR workClock[DEV_PROC_LINE_LEN];
    TD_CHAR errCnt[DEV_PROC_LINE_LEN];
#if defined(__OHOS__)
    TD_CHAR cid[DEV_PROC_LINE_LEN];
#endif
    TD_CHAR devType[DEV_PROC_LINE_LEN];
} DevMciInfo;

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
static TD_VOID STG_DEVINFO_ChangeEnd(char * procLineStr)
{
    TD_S32 len = strlen(procLineStr);
    for (TD_S32 i = len - 1; i >= 0; i--) {
        if (*(procLineStr + i) != ' ') {
            if (i + 1 >= len) {
                return;
            }
            *(procLineStr + i + 1) = '\0';
            return;
        }
    }
    return;
}

static TD_S32 STG_DEVINFO_ParseMmc(const char *procLineStr, DevMciInfo *mciInfo)
{
    TD_S32 fmtCount = 0;
    TD_CHAR *matchStr = NULL;
    if ((matchStr = strstr(procLineStr, "capacity_type          :")) != NULL) {
        matchStr = matchStr + strlen("capacity_type          :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->devType, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "work_mode              :")) != NULL) {
        matchStr = matchStr + strlen("work_mode              :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->workMode, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "speed_class            :")) != NULL) {
        matchStr = matchStr + strlen("speed_class            :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->speedClass, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "_speed_grade        :")) != NULL) {
        matchStr = matchStr + strlen("_speed_grade        :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->speedGrade, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "card_work_clock        :")) != NULL) {
        matchStr = matchStr + strlen("card_work_clock        :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->workClock, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "error_count              :")) != NULL) {
        matchStr = matchStr + strlen("error_count              :");
        STG_DEVINFO_ChangeEnd(matchStr);
        fmtCount = snprintf_s(mciInfo->errCnt, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else {
#if defined(__OHOS__)
        if ((matchStr = strstr(procLineStr, "cid: ")) != NULL) {
            matchStr = matchStr + strlen("cid: ");
            STG_DEVINFO_ChangeEnd(matchStr);
            fmtCount = snprintf_s(mciInfo->cid, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
        }
#endif
    }
    if (fmtCount < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s failed\n");
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}
#else
static TD_S32 STG_DEVINFO_ParseMci(const char *procLineStr, DevMciInfo *mciInfo)
{
    TD_S32 fmtCount = 0;
    TD_CHAR *end = NULL;
    TD_CHAR *matchStr = NULL;
    if ((matchStr = strstr(procLineStr, "Type: ")) != NULL) {
        matchStr = matchStr + strlen("Type: ");
        end = strchr(matchStr, ' ');
        if ((end != NULL) && ((end - matchStr) > 0)) {
            fmtCount = strncpy_s(mciInfo->devType, DEV_PROC_LINE_LEN, matchStr, (end - matchStr));
        }
    } else if ((matchStr = strstr(procLineStr, "Mode: ")) != NULL)  {
        matchStr = matchStr + strlen("Mode: ");
        fmtCount = snprintf_s(mciInfo->workMode, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "Speed Class: ")) != NULL) {
        matchStr = matchStr + strlen("Speed Class: ");
        fmtCount = snprintf_s(mciInfo->speedClass, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "Speed Grade: ")) != NULL) {
        matchStr = matchStr + strlen("Speed Grade: ");
        fmtCount = snprintf_s(mciInfo->speedGrade, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "Card work clock: ")) != NULL) {
        matchStr = matchStr + strlen("Card work clock: ");
        fmtCount = snprintf_s(mciInfo->workClock, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else if ((matchStr = strstr(procLineStr, "error count: ")) != NULL) {
        matchStr = matchStr + strlen("error count: ");
        fmtCount = snprintf_s(mciInfo->errCnt, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
    } else {
#if defined(__OHOS__)
        if ((matchStr = strstr(procLineStr, "cid: ")) != NULL) {
            matchStr = matchStr + strlen("cid: ");
            fmtCount = snprintf_s(mciInfo->cid, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s", matchStr);
        }
#endif
    }
    if (fmtCount < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "snprintf_s failed\n");
        return TD_FAILURE;
    }
    return TD_SUCCESS;
}
#endif

static TD_S32 STG_DEVINFO_Parse(const char *procLineStr, DevMciInfo *mciInfo)
{
    TD_S32 ret = TD_SUCCESS;
#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
    ret = STG_DEVINFO_ParseMmc(procLineStr, mciInfo);
#else
    ret = STG_DEVINFO_ParseMci(procLineStr, mciInfo);
#endif
    if (ret != TD_SUCCESS) {
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    return TD_SUCCESS;
}
static TD_S32 STG_DEVINFO_ParseConnectInfo(TD_CHAR *procLineStr, TD_U32 lineSize, FILE *proc,
    DevMciInfo *devInfo)
{
    TD_S32 ret = TD_SUCCESS;
    if (lineSize != DEV_PROC_LINE_LEN) {
        OT_LOG_ERR(MODULE_STORAGE, "line size is error\n");
        return TD_FAILURE;
    }
    while (fgets(procLineStr, DEV_PROC_LINE_LEN - 1, proc) != NULL) {
#if !((defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__))
        TD_CHAR *tmp = strstr(procLineStr, "MCI");
        if (tmp != NULL) {
            break;
        }
#endif
        size_t procLen = strlen(procLineStr);
        if ((procLen >= 1) && ((procLen - 1) < DEV_PROC_LINE_LEN)) {
            procLineStr[procLen - 1] = '\0';
        } else {
            procLineStr[0] = '\0';
        }
        ret = STG_DEVINFO_Parse(procLineStr, devInfo);
        if (ret != TD_SUCCESS) {
            break;
        }
    }
    return ret;
}

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
static TD_S32 STG_DEVINFO_GetLocMmc(TD_CHAR *procLineStr, int len, FILE *devMciProc, DevInfoCtx *devInfoCtx)
{
    TD_CHAR *tmp = NULL;
    while (fgets(procLineStr, len, devMciProc) != NULL) {
        tmp = strstr(procLineStr, "card_status");
        if (tmp != NULL) {
            break;
        }
    }
    if (tmp == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "not found card_status in %s\n", devInfoCtx->devMciProcPath);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    return TD_SUCCESS;
}
#else
static TD_S32 STG_DEVINFO_GetLocMci(TD_CHAR *procLineStr, int len, FILE *devMciProc, DevInfoCtx *devInfoCtx)
{
    TD_CHAR *tmp = NULL;
    while (fgets(procLineStr, len, devMciProc) != NULL) {
        tmp = strstr(procLineStr, devInfoCtx->devPort);
        if (tmp != NULL) {
            break;
        }
    }

    if (tmp == NULL) {
        TD_S32 ret = OT_ERR_STORAGE_ILLEGAL_PARAM;
        OT_LOG_ERR(MODULE_STORAGE, "dev port is not found\n");
        return ret;
    }
    return TD_SUCCESS;
}
#endif

static TD_S32 STG_DEVINFO_ReadMCI(DevInfoCtx *devInfoCtx, DevMciInfo *mciInfo)
{
    TD_S32 ret = TD_SUCCESS;
    TD_CHAR procLineStr[DEV_PROC_LINE_LEN] = { 0 };
    TD_CHAR mciPath[PATH_MAX + 1] = { 0 };
    if (realpath(devInfoCtx->devMciProcPath, mciPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "realpath error, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    (TD_VOID)pthread_mutex_lock(&g_readMciInfoLock);
    (TD_VOID)pthread_mutex_lock(&devInfoCtx->devMciProcLock);
    FILE *devMciProc = fopen(mciPath, "r");
    if (devMciProc == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "open file failure, system errno(%d)!\n", errno);
        (TD_VOID)pthread_mutex_unlock(&devInfoCtx->devMciProcLock);
        (TD_VOID)pthread_mutex_unlock(&g_readMciInfoLock);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
    ret = STG_DEVINFO_GetLocMmc(procLineStr, DEV_PROC_LINE_LEN, devMciProc, devInfoCtx);
#else
    ret = STG_DEVINFO_GetLocMci(procLineStr, DEV_PROC_LINE_LEN, devMciProc, devInfoCtx);
#endif
    if (ret != TD_SUCCESS) {
        goto CLOSE_FILE;
    }
    if (strstr(procLineStr, STG_DEVINFO_STATE_CONNECTED)) {
        mciInfo->devState = STG_DEV_STATE_CONNECTED;
        ret = STG_DEVINFO_ParseConnectInfo(procLineStr, DEV_PROC_LINE_LEN, devMciProc, mciInfo);
    } else if (strstr(procLineStr, STG_DEVINFO_STATE_UNPLUGGED)) {
        mciInfo->devState = STG_DEV_STATE_UNPLUGGED;
    } else if (strstr(procLineStr, STG_DEVINFO_STATE_INIT_FAILED)) {
        mciInfo->devState = STG_DEV_STATE_CONNECT_FAIL;
    } else if (strstr(procLineStr, STG_DEVINFO_STATE_CONNECTING)) {
        mciInfo->devState = STG_DEV_STATE_CONNECTING;
    } else {
        OT_LOG_ERR(MODULE_STORAGE, "mci_Info dev state is  unknown\n");
        mciInfo->devState = STG_DEV_STATE_IDEL;
    }

CLOSE_FILE:
    if (fclose(devMciProc) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "close file failure, system errno(%d)!\n", errno);
    }
    (TD_VOID)pthread_mutex_unlock(&devInfoCtx->devMciProcLock);
    (TD_VOID)pthread_mutex_unlock(&g_readMciInfoLock);
    return ret;
}

#if (!defined(__OHOS__))
static TD_S32 STG_DEVINFO_ReadCID(const TD_CHAR *procPath, TD_CHAR *cid)
{
    TD_S32 ret = TD_SUCCESS;
    TD_CHAR procRealPath[PATH_MAX + 1] = { 0 };

    if ((procPath == NULL) || (cid == NULL)) {
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

    if (realpath(procPath, procRealPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "open file failure, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    FILE *procFile = fopen(procRealPath, "r");
    if (procFile == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "open file failure, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    if (fgets(cid, OT_STORAGE_PATH_LEN_MAX - 1, procFile) == NULL) {
        ret = OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
        OT_LOG_ERR(MODULE_STORAGE, "read file failure, system errno(%d)!\n", errno);
    } else {
        size_t szStrLen = strlen(cid);
        if ((szStrLen > 1) && (szStrLen < OT_STORAGE_PATH_LEN_MAX)) {
            cid[szStrLen - 1] = '\0';
        } else {
            cid[0] = '\0';
        }
    }

    if (fclose(procFile) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "close file failure, system errno(%d)!\n", errno);
    }

    return ret;
}
#endif

static TD_VOID STG_DEVINFO_WorkModeLevel(const TD_CHAR *workMode, TD_U32 workModeLen,
    OT_STORAGE_TRANSMISSION_SPEED_E *speed)
{
    MW_UNUSED(workModeLen);
    if ((strstr(workMode, STG_DEVINFO_HS) != NULL) && (strstr(workMode, STG_DEVINFO_UHS) == NULL)) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_4_10M;
        return;
    }

    if (strstr(workMode, STG_DEVINFO_UHS_SDR12) != NULL) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_1_4M;
    } else if (strstr(workMode, STG_DEVINFO_UHS_SDR25) != NULL) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_4_10M;
    } else if ((strstr(workMode, STG_DEVINFO_UHS_SDR50) != NULL) ||
               (strstr(workMode, STG_DEVINFO_UHS_DDR50) != NULL) ||
               (strstr(workMode, STG_DEVINFO_UHS_SDR104) != NULL)) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_10_30M;
    } else if (strstr(workMode, STG_DEVINFO_UHS_DDR200) != NULL) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_30_50M;
    } else {
        OT_LOG_INFO(MODULE_STORAGE, "workmode not recongize!\n");
        *speed = OT_STORAGE_TRANSMISSION_SPEED_BUTT;
    }
    return;
}

static TD_VOID STG_DEVINFO_ClassTypeLevel(const TD_CHAR *speedClass, TD_U32 speedClassLen,
    OT_STORAGE_TRANSMISSION_SPEED_E *speed)
{
    MW_UNUSED(speedClassLen);
    if ((strstr(speedClass, STG_DEVINFO_SPEED_CLASS_10) != NULL)) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_10_30M;
    } else if (strstr(speedClass, STG_DEVINFO_SPEED_CLASS_6) != NULL) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_4_10M;
    } else if ((strstr(speedClass, STG_DEVINFO_SPEED_CLASS_4) != NULL) ||
               (strstr(speedClass, STG_DEVINFO_SPEED_CLASS_2) != NULL)) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_1_4M;
    } else {
        OT_LOG_INFO(MODULE_STORAGE, "speedClass not recongize!\n");
        *speed = OT_STORAGE_TRANSMISSION_SPEED_BUTT;
    }
    return;
}

static TD_VOID STG_DEVINFO_SpeedGradeLevel(const TD_CHAR *speedGrade, TD_U32 speedGradeLen,
    OT_STORAGE_TRANSMISSION_SPEED_E *speed)
{
    MW_UNUSED(speedGradeLen);
    if ((strstr(speedGrade, STG_DEVINFO_SPEED_GRADE_HIGH) != NULL)) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_10_30M;
    } else if (strstr(speedGrade, STG_DEVINFO_SPEED_GRADE_LOW) != NULL) {
        *speed = OT_STORAGE_TRANSMISSION_SPEED_4_10M;
    } else {
        OT_LOG_INFO(MODULE_STORAGE, "speedGrade not recongize!\n");
        *speed = OT_STORAGE_TRANSMISSION_SPEED_BUTT;
    }
    return;
}

static TD_VOID STG_DEVINFO_CalcTransSpeed(const DevMciInfo *devInfo, OT_STORAGE_TRANSMISSION_SPEED_E *speed)
{
    OT_STORAGE_TRANSMISSION_SPEED_E baseSpeed;
    OT_STORAGE_TRANSMISSION_SPEED_E typeSpeed;
    STG_DEVINFO_WorkModeLevel(devInfo->workMode, DEV_PROC_LINE_LEN, &baseSpeed);
    STG_DEVINFO_ClassTypeLevel(devInfo->speedClass, DEV_PROC_LINE_LEN, &typeSpeed);
    baseSpeed = (typeSpeed > baseSpeed) ? baseSpeed : typeSpeed;
    STG_DEVINFO_SpeedGradeLevel(devInfo->speedGrade, DEV_PROC_LINE_LEN, &typeSpeed);
    baseSpeed = (typeSpeed > baseSpeed) ? baseSpeed : typeSpeed;
    *speed = baseSpeed;
    if ((*speed) == OT_STORAGE_TRANSMISSION_SPEED_BUTT) {
        OT_LOG_ERR(MODULE_STORAGE, "speed not recongize!\n");
    } else {
        OT_LOG_DEBUG(MODULE_STORAGE, "speed[%d]!\n", *speed);
    }
}

static TD_S32 STG_DEVINFO_IsDevPortValid(DevInfoCtx *devInfoCtx)
{
    TD_CHAR *devPortPos = NULL;
    TD_CHAR procLineStr[DEV_PROC_LINE_LEN] = { 0 };
    TD_CHAR mciPath[PATH_MAX + 1] = { 0 };
    if (realpath(devInfoCtx->devMciProcPath, mciPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "realpath error, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    (TD_VOID)pthread_mutex_lock(&g_readMciInfoLock);
    (TD_VOID)pthread_mutex_lock(&devInfoCtx->devMciProcLock);

    FILE *devMCIProc = fopen(mciPath, "r");
    if (devMCIProc == NULL) {
        (TD_VOID)pthread_mutex_unlock(&devInfoCtx->devMciProcLock);
        (TD_VOID)pthread_mutex_unlock(&g_readMciInfoLock);
        OT_LOG_ERR(MODULE_STORAGE, "open file failure, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    while (fgets(procLineStr, DEV_PROC_LINE_LEN - 1, devMCIProc) != NULL) {
        devPortPos = strstr(procLineStr, devInfoCtx->devPort);
        if (devPortPos != NULL) {
            break;
        }
    }

    TD_S32 ret = TD_SUCCESS;
    if ((devPortPos == NULL) || strstr(procLineStr, STG_DEVINFO_PORT_INVALID)) {
        OT_LOG_ERR(MODULE_STORAGE, "dev port(%s) is invalid!\n", devInfoCtx->devPort);
        ret = TD_FAILURE;
    }
    if (fclose(devMCIProc) != 0) {
        OT_LOG_ERR(MODULE_STORAGE, "close file failure, system errno(%d)!\n", errno);
        ret = TD_FAILURE;
    }
    (TD_VOID)pthread_mutex_unlock(&devInfoCtx->devMciProcLock);
    (TD_VOID)pthread_mutex_unlock(&g_readMciInfoLock);
    return ret;
}

#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
static TD_S32 STG_DEVINFO_InitPathMmc(TD_U8 portNo, const TD_CHAR *partionPath, DevInfoCtx *devInfoCtx)
{
    if (partionPath == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    TD_CHAR *mcipath = (TD_CHAR *)malloc(OT_STORAGE_PATH_LEN_MAX);
    if (mcipath == NULL) {
        return OT_STORAGE_FSTOOL_ERR_NOT_ENOUGH_MEMORY;
    }
    TD_S32 acret = sprintf_s(mcipath, OT_STORAGE_PATH_LEN_MAX, "%s%d%s", DEVI_MCI_PROC_PATH, portNo, "/status");
    if (acret < 0) {
        free(mcipath);
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->devMciProcPath snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    if (realpath(mcipath, devInfoCtx->devMciProcPath) == NULL) {
        free(mcipath);
        OT_LOG_ERR(MODULE_STORAGE, "Device MCI Proc path is not found errno %d!\n", errno);
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    free(mcipath);

#if (!defined(__OHOS__))
    acret = snprintf_s(devInfoCtx->devCidProcPath, PATH_MAX + 1, PATH_MAX, "%s%d%s", DEV_CID_PROC_PATH_TOP,
        0, DEV_CID_PROC_PATH_BOTTOM);
    if (acret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->devCidProcPath snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
#endif

    acret = snprintf_s(devInfoCtx->partionPath, OT_STORAGE_PATH_LEN_MAX,
        OT_STORAGE_PATH_LEN_MAX - 1, "%s", partionPath);
    if (acret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->partionPath snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    return TD_SUCCESS;
}
#else
static TD_S32 STG_DEVINFO_InitPathMci(TD_U8 portNo, const TD_CHAR *partionPath, DevInfoCtx *devInfoCtx)
{
    if (partionPath == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    if (realpath(DEVI_MCI_PROC_PATH, devInfoCtx->devMciProcPath) == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "Device MCI Proc path is not found errno %d!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = snprintf_s(devInfoCtx->devPort, DEV_PROC_LINE_LEN, DEV_PROC_LINE_LEN - 1, "%s%hu", STG_DEVINFO_MCI,
        portNo);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->devPort snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    ret = STG_DEVINFO_IsDevPortValid(devInfoCtx);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "dev port No is invalid!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }

#if (!defined(__OHOS__))
    ret = snprintf_s(devInfoCtx->devCidProcPath, PATH_MAX + 1, PATH_MAX, "%s%d%s", DEV_CID_PROC_PATH_TOP,
        0, DEV_CID_PROC_PATH_BOTTOM);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->devCidProcPath snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
#endif

    ret = snprintf_s(devInfoCtx->partionPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s", partionPath);
    if (ret < 0) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx->partionPath snprintf_s failed!\n");
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    return TD_SUCCESS;
}
#endif
static TD_S32 STG_DEVINFO_InitPath(TD_U8 portNo, const TD_CHAR *partionPath, DevInfoCtx *devInfoCtx)
{
    TD_S32 ret = TD_SUCCESS;
#if (defined __HI3516DV500__) || (defined __HI3519DV500__) || defined(__HI3516CV610__)
    ret = STG_DEVINFO_InitPathMmc(portNo, partionPath, devInfoCtx);
#else
    ret = STG_DEVINFO_InitPathMci(portNo, partionPath, devInfoCtx);
#endif
    return ret;
}
TD_S32 STG_DEVINFO_Create(TD_U8 portNo, TD_U8 errCountThr, const TD_CHAR *partionPath, TD_MW_PTR *devInfo)
{
    if (devInfo == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, " null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    DevInfoCtx *devInfoCtx = (DevInfoCtx *)malloc(sizeof(DevInfoCtx));
    if (devInfoCtx == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, " DevInfoCtx malloc failed\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    TD_S32 ret = memset_s(devInfoCtx, sizeof(DevInfoCtx), 0x00, sizeof(DevInfoCtx));
    if (ret != EOK) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx memset_s failed, ret=0x%x\n", ret);
        free(devInfoCtx);
        devInfoCtx = NULL;
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    if (pthread_mutex_init(&devInfoCtx->devMciProcLock, NULL) != TD_SUCCESS) {
        free(devInfoCtx);
        devInfoCtx = NULL;
        OT_LOG_ERR(MODULE_STORAGE, "init lock failed, system errno(%d)!\n", errno);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_DEVINFO_InitPath(portNo, partionPath, devInfoCtx);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx init path failed, ret=0x%x\n", ret);
        (TD_VOID)pthread_mutex_destroy(&devInfoCtx->devMciProcLock);
        free(devInfoCtx);
        devInfoCtx = NULL;
        return ret;
    }

    devInfoCtx->errCountThr = errCountThr;
    devInfoCtx->curErrorCnt = 0;
    *devInfo = devInfoCtx;
    return TD_SUCCESS;
}

TD_VOID STG_DEVINFO_Destroy(TD_MW_PTR devInfo)
{
    DevInfoCtx *devInfoCtx = (DevInfoCtx *)devInfo;
    if (devInfoCtx == NULL) {
        OT_LOG_ERR(MODULE_STORAGE, "devInfoCtx is null!\n");
        return;
    }
    (TD_VOID)pthread_mutex_destroy(&devInfoCtx->devMciProcLock);
    free(devInfo);
    return;
}

TD_S32 STG_DEVINFO_GetEventInfo(TD_MW_PTR devInfo, StgDevEventInfo *eventInfo)
{
    DevInfoCtx *devInfoCtx = (DevInfoCtx *)devInfo;
    if ((devInfoCtx == NULL) || (eventInfo == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    DevMciInfo info;
    TD_S32 ret = memset_s(&info, sizeof(DevMciInfo), 0x00, sizeof(DevMciInfo));
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "memset_s failed:%x!\n", ret);
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }

    ret = STG_DEVINFO_ReadMCI(devInfoCtx, &info);
    if (ret != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "read proc failure, and ret:%x!\n", ret);
        return ret;
    }
    eventInfo->devState = info.devState;
    if (info.devState == STG_DEV_STATE_CONNECTED) {
        TD_S32 errCnt = (TD_S32)strtol(info.errCnt, NULL, 0xA);
        if (errno == ERANGE) {
            OT_LOG_ERR(MODULE_STORAGE, "parse sd errcnt string overflow/underflow\n");
            errCnt = 1;
        }
        if ((errCnt > 0) && (devInfoCtx->errCountThr <= ((TD_U32)errCnt - devInfoCtx->curErrorCnt))) {
            // conect report error once.
            OT_LOG_ERR(MODULE_STORAGE, "sd err cnt %d happend \n", errCnt);
            devInfoCtx->curErrorCnt = (TD_U32)errCnt;
            eventInfo->errorCnt = (TD_U32)errCnt;
        } else {
            eventInfo->errorCnt = 0;
        }
    } else {
        devInfoCtx->curErrorCnt = 0;
        eventInfo->errorCnt = 0;
    }

    return TD_SUCCESS;
}

TD_S32 STG_DEVINFO_GetInfo(TD_MW_PTR devInfo, OT_STORAGE_DEV_INFO_S *stgDevInfo)
{
    DevInfoCtx *devInfoCtx = (DevInfoCtx *)devInfo;
    if ((devInfoCtx == NULL) || (stgDevInfo == NULL)) {
        OT_LOG_ERR(MODULE_STORAGE, "null pointer err\n");
        return OT_ERR_STORAGE_NULL_PTR;
    }
    DevMciInfo info;
    TD_S32 ret = memset_s(&info, sizeof(DevMciInfo), 0x00, sizeof(DevMciInfo));
    if (ret != EOK) {
        OT_LOG_ERR(MODULE_STORAGE, "STG_DEVINFO_GetInfo memset_s failed!\n");
        return OT_ERR_STORAGE_SYSTEM_CALL_FAILURE;
    }
    if ((ret = STG_DEVINFO_ReadMCI(devInfoCtx, &info)) != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, "read dev info failure, and ret:%x!\n", ret);
        return ret;
    }

    if (info.devState != STG_DEV_STATE_CONNECTED) {
        OT_LOG_ERR(MODULE_STORAGE, "get info failure for dev not connected!\n");
        return OT_ERR_STORAGE_DEV_DISCONNECT;
    }

    STG_DEVINFO_CalcTransSpeed(&info, &stgDevInfo->enTranSpeed);
    ret = snprintf_s(stgDevInfo->aszWorkMode, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        info.workMode);
    if (ret < 0) {
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    ret = snprintf_s(stgDevInfo->aszWorkClock, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        info.workClock);
    if (ret < 0) {
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
    ret = snprintf_s(stgDevInfo->aszDevType, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s", info.devType);
    if (ret < 0) {
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
#if (defined(__OHOS__))
    ret = snprintf_s(stgDevInfo->aszCID, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s", info.cid);
    if (ret < 0) {
        return OT_ERR_STORAGE_ILLEGAL_PARAM;
    }
#else
    if ((ret = STG_DEVINFO_ReadCID(devInfoCtx->devCidProcPath, stgDevInfo->aszCID)) != TD_SUCCESS) {
        OT_LOG_ERR(MODULE_STORAGE, " read CID failure, and ret:%x!\n", ret);
        return ret;
    }
#endif
    return TD_SUCCESS;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
