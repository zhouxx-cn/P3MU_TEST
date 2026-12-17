/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2018-2025. All rights reserved.
 * Description: storagemng module interface implementation
 * Author: Software Develop Team
 * Create: 2018-01-19
 */

#include "ss_storagemng.h"
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include "securec.h"
#include "ss_eventhub.h"
#include "ss_appcomm_util.h"
#include "ss_exfat.h"

#define STORAGEMNG_INSTANCE_MAX_CNT 1      /* maximum storagemng instance count */
#define STORAGEMNG_THRESHOLD_ERRCOUNT 1    /* error count threshlod */
#define STORAGEMNG_SECTOR_SIZE 512         /* sector size, Bytes */
#define STORAGEMNG_FRAGMENT_THR 20         /* fragment degree, the more value mean fragment degree less */
#define STORAGEMNG_CLUSTERSIZE (64 * 1024) /* cluster size,unit is byte */
#define STORAGEMNG_FSTOOL_PARTS 8
#define STORAGMNG_DEV_MMCBLK_SIZE 11      /* "/dev/mmcblk" length */
#define STORAGEMNG_PORT_MAX_CNT 9

#define DISKLABEL "abcdef"           /* disklable default : abcdef */

typedef struct { /* StorageMng Context */
    td_bool isUsed;
    TD_MW_PTR storageObj;
    OT_STORAGEMNG_Cfg cfg;
    OT_STORAGEMNG_Callback callback;
    OT_STORAGEMNG_FsType fsType;
    OT_FSTOOL_FORMAT_MODE_E formatMode;
} STORAGEMNG_Context;

static STORAGEMNG_Context g_storageCtx[STORAGEMNG_INSTANCE_MAX_CNT];

static td_s32 STORAGEMNG_GetCtxByMntPath(const td_char *mntPath, STORAGEMNG_Context **ctx)
{
    td_s32 index;
    for (index = 0; index < STORAGEMNG_INSTANCE_MAX_CNT; ++index) {
        if (g_storageCtx[index].isUsed &&
            (strncmp(g_storageCtx[index].cfg.mntPath, mntPath, OT_APPCOMM_MAX_PATH_LEN) == 0)) {
            *ctx = &g_storageCtx[index];
        }
    }

    if (*ctx == TD_NULL) {
        MLOGE("get context fail by MntPath[%s]\n", mntPath);
        return OT_STORAGEMNG_ENOTINIT;
    }
    return TD_SUCCESS;
}

static td_s32 STORAGEMNG_GetCtxByDevPath(const td_char *devPath, STORAGEMNG_Context **ctx)
{
    td_s32 index;
    for (index = 0; index < STORAGEMNG_INSTANCE_MAX_CNT; ++index) {
        if (g_storageCtx[index].isUsed &&
            (strncmp(g_storageCtx[index].cfg.devPath, devPath, OT_APPCOMM_MAX_PATH_LEN) == 0)) {
            *ctx = &g_storageCtx[index];
        }
    }

    if (*ctx == TD_NULL) {
        MLOGE("get context fail by DevPath[%s]\n", devPath);
        return OT_STORAGEMNG_ENOTINIT;
    }
    return TD_SUCCESS;
}

static OT_STORAGE_FSTOOL_ERR_E STORAGEMNG_FsCheck(const td_char *devPath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(devPath, OT_ERR_FSTOOL_ILLEGAL_PARAM);

    OT_FSTOOL_CHECK_CFG_S cfg;
    cfg.enMode = OT_FSTOOL_CHECK_MODE_DIRTY_MAIN_FAT;
    cfg.u32FragmentThr = STORAGEMNG_FRAGMENT_THR;
    cfg.parts = STORAGEMNG_FSTOOL_PARTS;
    return (OT_STORAGE_FSTOOL_ERR_E)SS_FSTOOL_Check(devPath, &cfg);
}

static OT_STORAGE_FSTOOL_ERR_E STORAGEMNG_ExfatCheck(const td_char *devPath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(devPath, OT_ERR_FSTOOL_ILLEGAL_PARAM);

    OT_EXFATTOOL_CHECK_CFG_S cfg;
    cfg.enMode = OT_EXFATTOOL_CHECK_MODE_DIRTY_MAIN_FAT;
    cfg.u32FragmentThr = STORAGEMNG_FRAGMENT_THR;
    cfg.parts = STORAGEMNG_FSTOOL_PARTS;
    return (OT_STORAGE_FSTOOL_ERR_E)SS_EXFAT_Check(devPath, &cfg);
}

#define STORAGEMNG_DEV_PATH_MAX_TIME_S 3
#define STORAGEMNG_DEV_PATH_TRCK_MS 100
#define STORAGEMNG_SHELL_CMD_MAX_LEN 128
#define STORAGEMNG_TIME_UNIT_S_TO_MS 1000
#define STORAGEMNG_TIME_UNIT_MS_TO_US 1000

static td_s32 STORAGEMNG_CheckDeviceValid(const td_char *device)
{
    td_char realPath[PATH_MAX] = {0};

    if (SS_RealPath(device, realPath, sizeof(realPath), TD_TRUE) != TD_NULL) {
        return TD_SUCCESS;
    } else {
        MLOGE("SS_RealPath failed\n");
        return TD_FAILURE;
    }
}

static td_s32 STORAGEMNG_CheckFsType(const td_char *devPath, td_bool *changePartition)
{
    td_s32 partitionNumber;
    td_char shellCmd[STORAGEMNG_SHELL_CMD_MAX_LEN] = {0};
    td_s32 ret;
    td_s32 portNo = devPath[STORAGMNG_DEV_MMCBLK_SIZE] - '0';
    if (portNo > STORAGEMNG_PORT_MAX_CNT) {
        MLOGE("invalid portNo, the max portNo is:%d", STORAGEMNG_PORT_MAX_CNT);
        return TD_FAILURE;
    }
    ret = snprintf_s(shellCmd, sizeof(shellCmd), sizeof(shellCmd) - 1, "fdisk -l | grep %s", devPath);
    if (ret < 0) {
        MLOGW("snprintf_s failed\n");
        return TD_FAILURE;
    }

    ret = SS_System((const td_char *)shellCmd);
    if (ret != 0) {
        ret = sscanf_s(devPath, "%*[^1-9]%i", &partitionNumber);
        if (ret <= 0) {
            MLOGW("sscanf_s failed\n");
            return TD_FAILURE;
        }

        MLOGI("Reset FAT32 type,devPath is %s, current number is %d\n", devPath, partitionNumber);
        ret = snprintf_s(shellCmd, sizeof(shellCmd), sizeof(shellCmd) - 1,
            "echo -e \"t\nb\n%d\nb\nw\n\" | fdisk /dev/mmcblk%d", partitionNumber, portNo);
        if (ret < 0) {
            MLOGW("snprintf_s failed\n");
            return TD_FAILURE;
        }

        ret = SS_System((const td_char *)shellCmd);
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "SS_System");
        sync();
        *changePartition = TD_TRUE;
    }

    return TD_SUCCESS;
}

static td_void STORAGEMNG_CheckDevPath(const td_char *devPath)
{
    td_u32 cnt;
    td_char shellCmd[STORAGEMNG_SHELL_CMD_MAX_LEN] = {0};
    td_char realPath[PATH_MAX] = {0};

    const td_u32 cntMax = STORAGEMNG_DEV_PATH_MAX_TIME_S * STORAGEMNG_TIME_UNIT_S_TO_MS / STORAGEMNG_DEV_PATH_TRCK_MS;
    for (cnt = 0; cnt < cntMax; cnt++) {
        if (SS_RealPath(devPath, realPath, sizeof(realPath), TD_TRUE) == TD_NULL) {
            MLOGE("--> check devPath fail ,rescan /dev/sys!!!\n");
            td_s32 ret = snprintf_s(shellCmd, sizeof(shellCmd), sizeof(shellCmd) - 1, "mdev -s /dev/sys");
            if (ret < 0) {
                MLOGW("snprintf_s failed\n");
                return;
            }

            ret = SS_System((const td_char *)shellCmd);
            OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "SS_System");
        } else {
            MLOGI("-->found dev node ,realPath[%s]\n", realPath);
            break;
        }
        SS_Usleep(STORAGEMNG_DEV_PATH_TRCK_MS * STORAGEMNG_TIME_UNIT_MS_TO_US);
    }
    MLOGI("-->after changePartition, check devPath cnt[%d] cntMax[%d]\n", cnt, cntMax);
}

static td_void STORAGEMNG_CheckDeviceProc(const td_char *devPath)
{
    td_s32 portNo = devPath[STORAGMNG_DEV_MMCBLK_SIZE] - '0';
    if (portNo > STORAGEMNG_PORT_MAX_CNT) {
        MLOGE("invalid portNo, the max portNo is:%d", STORAGEMNG_PORT_MAX_CNT);
        return;
    }
    td_char shellCmd[STORAGEMNG_SHELL_CMD_MAX_LEN] = {0};
    td_s32 ret = snprintf_s(shellCmd, sizeof(shellCmd), sizeof(shellCmd) - 1,
            "echo -e \"d\n1\nd\n2\nd\n3\nd\nn\np\n1\n\n\n\n\nt\nb\nw\n\" | fdisk /dev/mmcblk%d", portNo);
        if (ret < 0) {
            MLOGW("snprintf_s failed\n");
            return;
        }
    td_bool changePartition = TD_FALSE;
    ret = STORAGEMNG_CheckDeviceValid(devPath);
    if (ret != TD_SUCCESS) {
        MLOGI("--> Need create paration for format !!!\n");
        ret = SS_System((const td_char *)shellCmd);
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "SS_System");

        sync();
        changePartition = TD_TRUE;
    } else {
        MLOGD("--> start check fs type!\n");
        ret = STORAGEMNG_CheckFsType(devPath, &changePartition);
        if (ret < 0) {
            MLOGW("STORAGEMNG_CheckFsType failed\n");
            return;
        }
    }

    if (changePartition) {
        /* check devPath exist */
        STORAGEMNG_CheckDevPath(devPath);
    }
}

static OT_STORAGE_FSTOOL_ERR_E STORAGEMNG_FsFormat(const td_char *devPath, td_u64 clusterSize)
{
    STORAGEMNG_Context *ctx = TD_NULL;
    OT_APPCOMM_RETURN_IF_PTR_NULL(devPath, OT_ERR_FSTOOL_ILLEGAL_PARAM);
    td_s32 ret = STORAGEMNG_GetCtxByDevPath(devPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGE_FSTOOL_ERR_ERR_BUTT);
    if (ctx->cfg.mediumType == OT_STORAGEMNG_MEDIUM_TYPE_SD) {
        STORAGEMNG_CheckDeviceProc(devPath);
    }

    OT_FSTOOL_FORMAT_CFG_S formatCfg = {0};
    formatCfg.enMode = ctx->formatMode;
    formatCfg.u32ClusterSize = (td_u32)clusterSize;
    if (ctx->cfg.mediumType == OT_STORAGEMNG_MEDIUM_TYPE_EMMC) {
        formatCfg.enable4KAlignCheck = 0;
    } else {
        formatCfg.enable4KAlignCheck = 1;
    }
    formatCfg.parts = STORAGEMNG_FSTOOL_PARTS;
    return (OT_STORAGE_FSTOOL_ERR_E)SS_FSTOOL_Format(devPath, &formatCfg);
}

static OT_STORAGE_FSTOOL_ERR_E STORAGEMNG_ExfatFormat(const td_char *devPath, td_u64 clusterSize)
{
    STORAGEMNG_Context *ctx = TD_NULL;
    OT_APPCOMM_RETURN_IF_PTR_NULL(devPath, OT_ERR_FSTOOL_ILLEGAL_PARAM);
    td_s32 ret = STORAGEMNG_GetCtxByDevPath(devPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGE_FSTOOL_ERR_ERR_BUTT);
    if (ctx->cfg.mediumType == OT_STORAGEMNG_MEDIUM_TYPE_SD) {
        STORAGEMNG_CheckDeviceProc(devPath);
    }
    OT_EXFATTOOL_FORMAT_MODE_E exfatenMode = (OT_EXFATTOOL_FORMAT_MODE_E)ctx->formatMode;
    OT_EXFATTOOL_FORMAT_CFG_S formatCfg = {0};
    formatCfg.enMode = exfatenMode;
    formatCfg.u32ClusterSize = (td_u32)clusterSize;
    if (ctx->cfg.mediumType == OT_STORAGEMNG_MEDIUM_TYPE_EMMC) {
        formatCfg.enable4KAlignCheck = 0;
    } else {
        formatCfg.enable4KAlignCheck = 1;
    }
    formatCfg.parts = STORAGEMNG_FSTOOL_PARTS;
    memcpy_s(formatCfg.diskLabel, sizeof(DISKLABEL), DISKLABEL, sizeof(DISKLABEL));
    return (OT_STORAGE_FSTOOL_ERR_E)SS_EXFAT_Format(devPath, &formatCfg);
}

static td_s32 STORAGEMNG_FillEventId(OT_STORAGE_STATE_E state, OT_EVENT_S *event)
{
    switch (state) {
        case OT_STORAGE_STATE_DEV_UNPLUGGED:
            event->EventID = OT_EVENT_STORAGEMNG_DEV_UNPLUGED;
            break;
        case OT_STORAGE_STATE_DEV_CONNECTING:
            event->EventID = OT_EVENT_STORAGEMNG_DEV_CONNECTING;
            break;
        case OT_STORAGE_STATE_DEV_ERROR:
            event->EventID = OT_EVENT_STORAGEMNG_DEV_ERROR;
            break;
        case OT_STORAGE_STATE_FS_CHECKING:
            event->EventID = OT_EVENT_STORAGEMNG_FS_CHECKING;
            break;
        case OT_STORAGE_STATE_FS_CHECK_FAILED:
            event->EventID = OT_EVENT_STORAGEMNG_FS_CHECK_FAILED;
            break;
        case OT_STORAGE_STATE_FS_EXCEPTION:
            event->EventID = OT_EVENT_STORAGEMNG_FS_EXCEPTION;
            break;
        case OT_STORAGE_STATE_MOUNTED:
            event->EventID = OT_EVENT_STORAGEMNG_MOUNTED;
            break;
        case OT_STORAGE_STATE_MOUNT_FAILED:
            event->EventID = OT_EVENT_STORAGEMNG_MOUNT_FAILED;
            break;
        case OT_STORAGE_STATE_IDLE:
            MLOGD("Idle State, ignore\n");
            return TD_FAILURE;
        case OT_STORAGE_STATE_DEV_CONNECT_FAILED:
            event->EventID = OT_EVENT_STORAGEMNG_DEV_CONNECT_FAILED;
            break;
        default:
            MLOGW("Invalid State[%d]\n", state);
            return TD_FAILURE;
    }

    return TD_SUCCESS;
}

static td_void STORAGEMNG_OnStateChange(TD_MW_PTR storageObj, const td_char *partitionPath, OT_STORAGE_STATE_E state,
    td_s32 errCode)
{
    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 index;
    for (index = 0; index < STORAGEMNG_INSTANCE_MAX_CNT; ++index) {
        if (g_storageCtx[index].isUsed && storageObj == g_storageCtx[index].storageObj) {
            ctx = &g_storageCtx[index];
        }
    }

    if (ctx == TD_NULL) {
        MLOGW("Invalid storage obj\n");
        return;
    }

    OT_EVENT_S event = {0};
    td_s32 ret = STORAGEMNG_FillEventId(state, &event);
    if (ret != TD_SUCCESS) {
        MLOGE("STORAGEMNG_FillEventId failed\n");
        return;
    }

    MLOGI("DevPath[%s] State[%d]\n", partitionPath, state);
    event.arg1 = errCode;
    ret = snprintf_s(event.aszPayload, OT_APPCOMM_MAX_PATH_LEN, OT_APPCOMM_MAX_PATH_LEN - 1, "%s", partitionPath);
    if (ret < 0) {
        MLOGE("snprintf_s failed\n");
        return;
    }

    ret = SS_EVTHUB_Publish(&event);
    if (ret != TD_SUCCESS) {
        MLOGE("SS_EVTHUB_Publish failed\n");
        return;
    }
}

td_s32 SS_STORAGEMNG_RegisterEvent(td_void)
{
    td_s32 ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_DEV_UNPLUGED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_DEV_CONNECTING);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_DEV_ERROR);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_FS_CHECKING);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_FS_CHECK_FAILED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_FS_EXCEPTION);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_MOUNTED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_MOUNT_FAILED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    ret = SS_EVTHUB_Register(OT_EVENT_STORAGEMNG_DEV_CONNECT_FAILED);
    OT_APPCOMM_RETURN_IF_FAIL(ret, OT_STORAGEMNG_EREGISTER_EVENT);

    return TD_SUCCESS;
}

td_s32 STORAGEMNG_RegisterFstools(td_void)
{
    /* register fstool */
    OT_STORAGE_FS_TOOL_S fsTool;
    fsTool.pfnCheck = STORAGEMNG_FsCheck;
    fsTool.pfnFormat = STORAGEMNG_FsFormat;
    snprintf_truncated_s(fsTool.aszFSType, OT_STORAGE_PATH_LEN_MAX, "vfat");
    td_s32 ret = SS_STORAGE_RegisterFSTool(&fsTool);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);

    /* register exfattool */
    OT_STORAGE_FS_TOOL_S exfatTool;
    exfatTool.pfnCheck = STORAGEMNG_ExfatCheck;
    exfatTool.pfnFormat = STORAGEMNG_ExfatFormat;
    snprintf_truncated_s(exfatTool.aszFSType, OT_STORAGE_PATH_LEN_MAX, "exfat");
    ret = SS_STORAGE_RegisterFSTool(&exfatTool);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_Create(const OT_STORAGEMNG_Cfg *cfg, const OT_STORAGEMNG_Callback *callback)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(cfg, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(callback, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE((cfg->mediumType < OT_STORAGEMNG_MEDIUM_TYPE_BUTT) &&
        (cfg->mediumType >= OT_STORAGEMNG_MEDIUM_TYPE_SD), OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(cfg->devPortNo <= STORAGEMNG_PORT_MAX_CNT, OT_STORAGEMNG_EINVAL);
    /* Check Instance */
    STORAGEMNG_Context *ctx = TD_NULL;
    for (td_s32 i = 0; i < STORAGEMNG_INSTANCE_MAX_CNT; ++i) {
        if (g_storageCtx[i].isUsed) {
            if (strncmp(g_storageCtx[i].cfg.devPath, cfg->devPath, OT_APPCOMM_MAX_PATH_LEN) == 0) {
                MLOGW("[%s] mng has already create\n", cfg->devPath);
                return OT_STORAGEMNG_EINITIALIZED;
            }
        } else {
            ctx = &g_storageCtx[i];
            MLOGI("[%d]:devPath[%s] mntPath[%s] MediumType[%d] devPortNo[%u]\n", i, cfg->devPath, cfg->mntPath,
                cfg->mediumType, cfg->devPortNo);
        }
    }
    OT_APPCOMM_LOG_AND_RETURN_IF_EXPR_FALSE(ctx, OT_STORAGEMNG_EMAXINSTANCE, "beyond maximum instance");

    /* register fstool and exfattool */
    td_s32 ret = STORAGEMNG_RegisterFstools();
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "storagemng_register fstools");

    /* Create Storage Instance */
    OT_STORAGE_CFG_S storageCfg;
    storageCfg.u8DevPortNo = cfg->devPortNo;
    storageCfg.u8DevErrCountThr = STORAGEMNG_THRESHOLD_ERRCOUNT;
    ret = snprintf_s(storageCfg.aszPartitionPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s",
        cfg->devPath);
    if (ret < 0) {
        MLOGE("snprintf_s failed\n");
        return OT_STORAGEMNG_ESTORAGE;
    }

    ret = snprintf_s(storageCfg.aszMountPath, OT_STORAGE_PATH_LEN_MAX, OT_STORAGE_PATH_LEN_MAX - 1, "%s", cfg->mntPath);
    if (ret < 0) {
        MLOGE("snprintf_s failed\n");
        return OT_STORAGEMNG_ESTORAGE;
    }

    ctx->isUsed = TD_TRUE;
    ret = SS_STORAGE_Create(&storageCfg, STORAGEMNG_OnStateChange, &ctx->storageObj);
    if (ret != TD_SUCCESS) {
        ctx->isUsed = TD_FALSE;
        return OT_STORAGEMNG_ESTORAGE;
    }
    /* Storagemng Context Information */
    ctx->cfg = *cfg;
    ctx->callback = *callback;

    ctx->fsType = OT_STORAGEMNG_FSTYPE_VFAT;
    SS_FSTOOL_SetLogLevel(OT_FSTOOL_LOG_LEVEL_WARN);
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_Destroy(const td_char *mntPath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    /* preproc before destroy storage instance */
    if (ctx->callback.formatPreProc != TD_NULL) {
        ret = ctx->callback.formatPreProc(mntPath);
        OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);
    }

    /* destroy storage instance */
    ret = SS_STORAGE_Destroy(ctx->storageObj);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);

    /* unregister fsTool */
    td_char fsType[OT_STORAGE_PATH_LEN_MAX]; /* such as vfat/exfat/ntfs/nfs */
    snprintf_truncated_s(fsType, OT_STORAGE_PATH_LEN_MAX, "vfat");

    ret = SS_STORAGE_UnregisterFSTool((const td_char *)fsType);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);

    /* update ctx information */
    ctx->isUsed = TD_FALSE;
    ctx->storageObj = TD_NULL;
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_GetState(const td_char *mntPath, OT_STORAGE_STATE_E *state)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(state, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    ret = SS_STORAGE_GetState(ctx->storageObj, state);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);

    if ((*state != OT_STORAGE_STATE_MOUNTED) && (*state != OT_STORAGE_STATE_DEV_UNPLUGGED)) {
        MLOGW("State[%d]\n", *state);
    }
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_GetFsInfo(const td_char *mntPath, OT_STORAGE_FS_INFO_S *fsInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(fsInfo, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    ret = SS_STORAGE_GetFSInfo(ctx->storageObj, fsInfo);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);

    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_GetDevInfo(const td_char *mntPath, OT_STORAGE_DEV_INFO_S *devInfo)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_PTR_NULL(devInfo, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    ret = SS_STORAGE_GetDevInfo(ctx->storageObj, devInfo);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);
    MLOGD("CID[%s] WorkClock[%s] WorkMode[%s] TranSpeed[%d]\n",
        devInfo->aszCID, devInfo->aszWorkClock, devInfo->aszWorkMode, devInfo->enTranSpeed);

    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_SetFsType(const td_char *mntPath, OT_STORAGEMNG_FsType fsType)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);
    if (fsType < OT_STORAGEMNG_FSTYPE_VFAT || fsType > OT_STORAGEMNG_FSTYPE_EXFAT) {
        MLOGE("fsType(%d),invalid\n", fsType);
        return OT_STORAGEMNG_EINTER;
    }
    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);
    ctx->fsType = fsType;
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_Format(const td_char *mntPath, OT_FSTOOL_FORMAT_MODE_E mode)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE((mode < OT_FSTOOL_FORMAT_MODE_BUTT) && (mode >= OT_FSTOOL_FORMAT_MODE_ADVANCED),
        OT_STORAGEMNG_EINVAL);

    const td_char *fsType = TD_NULL;
    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);
    switch (ctx->fsType) {
        case OT_STORAGEMNG_FSTYPE_VFAT:
            fsType = "vfat";
            break;
        case OT_STORAGEMNG_FSTYPE_EXFAT:
            fsType = "exfat";
            break;
        default:
            MLOGE("fsType(%d),invalid\n", ctx->fsType);
            return OT_STORAGEMNG_EINTER;
    }

    if (ctx->callback.formatPreProc != TD_NULL) {
        ret = ctx->callback.formatPreProc(mntPath);
        OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);
    }

    ctx->formatMode = mode;
    ret = SS_STORAGE_Format(ctx->storageObj, fsType, STORAGEMNG_CLUSTERSIZE);
    if (ret != TD_SUCCESS) {
        td_char cmd[OT_APPCOMM_COMM_STR_LEN];
        ret = snprintf_s(cmd, OT_APPCOMM_COMM_STR_LEN, OT_APPCOMM_COMM_STR_LEN - 1, "fuser -m %s", mntPath);
        if (ret < 0) {
            MLOGE("snprintf_s failed\n");
            return OT_STORAGEMNG_ESTORAGE;
        }

        ret = SS_System((const td_char *)cmd);
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "exe cmd");

        ret = SS_System("ps");
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "exe ps");

        ret = SS_System("lsof");
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "exe lsof");

        ret = SS_System("ls /dev/mmc* -l");
        OT_APPCOMM_LOG_IF_EXPR_FALSE(ret == 0, "exe ls");

        return OT_STORAGEMNG_ESTORAGE;
    }
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_Pause(const td_char *mntPath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    ret = SS_STORAGE_Pause(ctx->storageObj);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);
    return TD_SUCCESS;
}

td_s32 SS_STORAGEMNG_Resume(const td_char *mntPath)
{
    OT_APPCOMM_RETURN_IF_PTR_NULL(mntPath, OT_STORAGEMNG_EINVAL);

    STORAGEMNG_Context *ctx = TD_NULL;
    td_s32 ret = STORAGEMNG_GetCtxByMntPath(mntPath, &ctx);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, ret);

    ret = SS_STORAGE_Resume(ctx->storageObj);
    OT_APPCOMM_RETURN_IF_EXPR_FALSE(ret == TD_SUCCESS, OT_STORAGEMNG_ESTORAGE);
    return TD_SUCCESS;
}

