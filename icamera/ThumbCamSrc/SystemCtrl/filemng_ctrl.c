/**
 * @file    filemng_ctrl.c
 * @brief   文件索引控制门面实现：filemng 就绪编排 + 录像文件登记 + 断电修复
 *
 * 设计原因：
 *   filemng 的就绪依赖两件异步事实：SD 挂载完成（storagemng MOUNTED）与
 *   DTCF 索引扫描（SetDiskState(TRUE) 内部 SS_DTCF_Init+Scan）。挂载事件
 *   到达时机不定，故就绪编排挂在事件流上而非 main 流程：SD_INSERT →
 *   工作线程串行执行 Init→SetDiskState→CheckDiskSpace→Repair，SD_REMOVE
 *   → SetDiskState(FALSE)。Repair 可能遍历修复多个 MP4（SS_MP4_RepairFile
 *   读全文件），耗时秒级，放工作线程避免占用 hub 派发线程。
 *
 *   录像文件登记走 recordmng 的 FILE_END 事件（payload=完整路径），hub
 *   异步回调内直接 AddFile：SDK demo 同款路径；AddFile 仅 DTCF 索引登记
 *   （含少量 fsync），短小可接受，失败仅日志不致命（ENOTMAIN/EEXIST 为
 *   demo 认定的良性返回）。
 *
 * 时序约束：
 *   - filemng_ctrl_init 须在 rec_ctrl_init 之后（RECMNG 事件须已注册进 hub
 *     才能订阅）；
 *   - warningStage/guaranteedStage 由首次 Init 时卡容量换算烘焙，换卡后
 *     不重算（SS_FILEMNG_Init 幂等忽略新配置，SDK 语义；单卡槽场景无碍）。
 *
 * 风险与注意事项：
 *   - 循环覆盖使能条件：guaranteedStage >= warningStage 且 > 0（filemng
 *     spacemonitor IsNeedCover 判定）；本配置 warning 5% / guaranteed 8%，
 *     且覆盖动作要求 recordingCnt>0（录像中）。
 *   - 修复登记发生在 GenerateFileName（写 .LastFileName 清单，上限 4 条），
 *     上电 Repair 按清单逐个 SS_MP4_RepairFile；清单只救最近 4 个文件，
 *     更早的断电文件不在保护范围（SDK 机制如此）。
 */

#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <string.h>

#include "filemng_ctrl.h"
#include "storage_ctrl.h"    /* STORAGE_CTRL_MNT_PATH：挂载点单一事实源 */
#include "ss_filemng_dtcf.h" /* SDK：SS_FILEMNG_* / OT_FILEMNG_DtcfCfg */
#include "ss_storagemng.h"   /* SDK：SS_STORAGEMNG_GetFsInfo */
#include "eventhub.h"
#include "eventhub_events.h"
#include "global_macro.h"
#include "LogManager.h"

/* 日志归 SD 模块位（存储域共用位段，log_module 单独开关） */
#define FM_LOG_E(format...) LOG_E(LOG_MODULE_SD, format)
#define FM_LOG_W(format...) LOG_W(LOG_MODULE_SD, format)
#define FM_LOG_I(format...) LOG_I(LOG_MODULE_SD, format)

/* ============================ 板级配置 ============================ */
/* DTCF 目录布局：rootDir 为空 = 文件直接落挂载点下的 dirName 子目录
 * （与 SDK demo CV610 ini 同款）；DTCF_DIR_NORM_FRONT 录像、
 * DTCF_DIR_PHOTO_FRONT 拍照（拍照登记阶段 4 接入） */
#define FM_ROOT_DIR ""
#define FM_DIR_NORM "norm"
#define FM_DIR_PHOTO "photo"

/* 空间治理水位（占卡容量百分比，Init 时换算为 MB）：
 * warning 触发 SPACE_FULL 事件；guaranteed >= warning 且 > 0 时启用
 * spacemonitor 自动循环覆盖（删最旧录像保新录像可写） */
#define FM_WARN_STAGE_PCT 5
#define FM_GUAR_STAGE_PCT 8

/* 修复配置：断电修复数据（mp4 repairUnit 产出）+ .LastFileName 清单 */
#define FM_REPAIR_TOPDIR ".thumbcam"

/* 工作线程请求位 */
#define FM_REQ_MOUNT (1 << 0)
#define FM_REQ_UNMOUNT (1 << 1)

/* filemng_ls 默认最大打印条数 */
#define FM_LIST_DEFAULT_MAX 64

/* ============================ 内部状态 ============================ */

static int s_inited;                                         /* 0 未初始化 / 1 已初始化 */
static volatile int s_diskReady;                             /* SetDiskState(TRUE) 成功后置 1 */
static eventhub_subscriber_t s_sub;                          /* 业务桥订阅者（SD + SDK 域事件共用） */
static pthread_t s_workTid;                                  /* 就绪编排工作线程 */
static volatile int s_quit;                                  /* 工作线程退出标志（仅进程退出置位） */
static sem_t s_reqSem;                                       /* 请求信号量（回调内 post，异步安全） */
static int s_reqFlag;                                        /* 待处理请求位（FM_REQ_*） */
static pthread_mutex_t s_reqMtx = PTHREAD_MUTEX_INITIALIZER; /* 保护 s_reqFlag */

/* ============================ 就绪编排（工作线程上下文） ============================ */

/**
 * @brief  SD 挂载就绪编排：算水位 → Init → 使能 → 空间检查 → 断电修复
 * @note   全链路幂等：Init 重复调用返回成功，SetDiskState 状态不变时跳过；
 *         单步失败即中止（s_diskReady 不置位，recstart 会被 getFilenameCb 拒绝）
 */
static void filemng_process_mount(void)
{
    OT_STORAGE_FS_INFO_S fsInfo;
    if (SS_STORAGEMNG_GetFsInfo(STORAGE_CTRL_MNT_PATH, &fsInfo) != 0)
    {
        FM_LOG_E("GetFsInfo failed (mnt=%s)", STORAGE_CTRL_MNT_PATH);
        return;
    }
    if (fsInfo.u64TotalSize == 0)
    {
        FM_LOG_E("fs total size is 0, mount not ready");
        return;
    }

    OT_FILEMNG_CommCfg commCfg;
    OT_FILEMNG_DtcfCfg dtcfCfg;
    (void)memset(&commCfg, 0, sizeof(commCfg));
    (void)memset(&dtcfCfg, 0, sizeof(dtcfCfg));

    (void)snprintf(commCfg.mntPath, sizeof(commCfg.mntPath), "%s", STORAGE_CTRL_MNT_PATH);
    commCfg.repairCfg.enable = TD_TRUE;
    commCfg.repairCfg.isParseExtraMdat = TD_TRUE; /* 解析 mdat 尾部残留帧，修复率更高 */
    /* 尾斜杠：repairer 拼接为 rootPath+topDirName 直连 */
    (void)snprintf(commCfg.repairCfg.rootPath, sizeof(commCfg.repairCfg.rootPath), "%s/", STORAGE_CTRL_MNT_PATH);
    (void)snprintf(commCfg.repairCfg.topDirName, sizeof(commCfg.repairCfg.topDirName), "%s", FM_REPAIR_TOPDIR);

    (void)snprintf(dtcfCfg.rootDir, sizeof(dtcfCfg.rootDir), "%s", FM_ROOT_DIR);
    (void)snprintf(dtcfCfg.dirNames[DTCF_DIR_NORM_FRONT], OT_DIR_LEN_MAX, "%s", FM_DIR_NORM);
    (void)snprintf(dtcfCfg.dirNames[DTCF_DIR_PHOTO_FRONT], OT_DIR_LEN_MAX, "%s", FM_DIR_PHOTO);
    /* sharePercent=0：不做录像/紧急分区配比（拇指相机单录像目录）；preAlloc=0 */
    dtcfCfg.sharePercent = 0;
    dtcfCfg.warningStage = (td_u32)((fsInfo.u64TotalSize >> 20) * FM_WARN_STAGE_PCT / 100); /* Byte→MB */
    dtcfCfg.guaranteedStage = (td_u32)((fsInfo.u64TotalSize >> 20) * FM_GUAR_STAGE_PCT / 100);

    td_s32 ret = SS_FILEMNG_Init(&commCfg, &dtcfCfg);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_Init failed: 0x%08x", ret);
        return;
    }

    /* 内部完成 SS_DTCF_Init + 全量扫描；失败多为目录不可写 */
    ret = SS_FILEMNG_SetDiskState(TD_TRUE);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_SetDiskState(TRUE) failed: 0x%08x", ret);
        return;
    }
    s_diskReady = 1;
    FM_LOG_I("filemng ready (warn=%uMB guar=%uMB)", dtcfCfg.warningStage, dtcfCfg.guaranteedStage);

    /* 未知文件比例检查（EUNIDENTIFICATION = 有大量非 DTCF 文件，警告不阻断） */
    ret = SS_FILEMNG_CheckDiskSpace();
    if (ret == OT_FILEMNG_EUNIDENTIFICATION)
    {
        FM_LOG_W("too many unidentified files on card");
    }
    else if (ret != TD_SUCCESS)
    {
        FM_LOG_W("CheckDiskSpace: 0x%08x", ret);
    }

    /* 断电恢复：按 .LastFileName 清单逐个 SS_MP4_RepairFile（无清单即空转） */
    ret = SS_FILEMNG_Repair();
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_Repair failed: 0x%08x", ret);
    }
    else
    {
        FM_LOG_I("repair check done");
    }
}

/**
 * @brief  SD 拔出/卸载处理：逆使能 filemng（内部 DTCF DeInit + spacemonitor 停）
 */
static void filemng_process_unmount(void)
{
    if (!s_diskReady)
    {
        return;
    }
    s_diskReady = 0;

    td_s32 ret = SS_FILEMNG_SetDiskState(TD_FALSE);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_SetDiskState(FALSE) failed: 0x%08x", ret);
        s_diskReady = 1; /* 逆使能失败保持原状态，避免 is_ready 误判 */
        return;
    }
    FM_LOG_I("filemng disabled (sd removed)");
}

/**
 * @brief  工作线程：串行消化挂载/拔卡请求（合并同窗口内的重复请求）
 */
static void *filemng_work_thread(void *arg)
{
    PRT_TID_NAME("filemng_work");
    (void)arg;

    while (1)
    {
        while (sem_wait(&s_reqSem) == -1 && errno == EINTR)
        {
            /* 信号中断重等 */
        }
        if (s_quit)
        {
            break;
        }

        for (;;)
        {
            pthread_mutex_lock(&s_reqMtx);
            int flag = s_reqFlag;
            s_reqFlag = 0;
            pthread_mutex_unlock(&s_reqMtx);
            if (flag == 0)
            {
                break;
            }
            if (flag & FM_REQ_UNMOUNT)
            {
                filemng_process_unmount(); /* 先处理拔卡：拔卡优先级高于重新挂载 */
            }
            if (flag & FM_REQ_MOUNT)
            {
                filemng_process_mount();
            }
        }
    }
    return NULL;
}

/**
 * @brief  投递请求到工作线程（hub 回调上下文，非阻塞）
 */
static void filemng_post_request(int flag)
{
    pthread_mutex_lock(&s_reqMtx);
    s_reqFlag |= flag;
    pthread_mutex_unlock(&s_reqMtx);
    (void)sem_post(&s_reqSem);
}

/* ============================ hub 事件桥 ============================ */

/**
 * @brief  业务桥：SD 事件转发工作线程、FILE_END 登记文件、SDK filemng 事件留痕
 * @return 0 始终 0（异常仅记日志，不向 hub 反馈）
 * @note   异步派发（hub 线程）：本回调内只允许非阻塞操作；AddFile 为 DTCF
 *         索引登记（含 fsync），毫秒级，与 SDK demo 调用位置一致
 */
static int filemng_bridge_handler(const eventhub_event_t *event, void *user_data)
{
    (void)user_data;

    if (event == NULL)
    {
        FM_LOG_E("bridge got null event");
        return 0;
    }

    switch (event->event_id)
    {
    case EVENTHUB_EV_SD_INSERT:
        filemng_post_request(FM_REQ_MOUNT);
        break;

    case EVENTHUB_EV_SD_REMOVE:
        filemng_post_request(FM_REQ_UNMOUNT);
        break;

    /* 录像文件落盘完成：登记进 DTCF 索引（payload = 完整路径）。
     * ENOTMAIN=非主文件（子码流名）、EEXIST=已登记，均为良性 */
    case EVENTHUB_EV_RECMNG_FILE_END:
    case EVENTHUB_EV_RECMNG_MANUAL_SPLIT_FILE_END:
    {
        const td_char *filePath = (const td_char *)event->payload; /* hub payload 为 uint8_t[] */
        td_s32 ret = SS_FILEMNG_AddFile(filePath);
        if (ret == OT_FILEMNG_ENOTMAIN || ret == OT_FILEMNG_EEXIST)
        {
            FM_LOG_I("add file benign: %s ret=0x%08x", filePath, ret);
        }
        else if (ret != TD_SUCCESS)
        {
            FM_LOG_E("AddFile %s failed: 0x%08x", filePath, ret);
        }
        else
        {
            FM_LOG_I("file indexed: %s", filePath);
        }
        break;
    }

    /* SDK filemng 自身事件：阶段 3 仅日志留痕（spacemonitor 的满/恢复、
     * 修复三态、扫描结果），业务事件翻译（SD_FULL 等）留阶段 4 */
    case EVENTHUB_EV_FILEMNG_SCAN_COMPLETED:
        FM_LOG_I("scan completed");
        break;
    case EVENTHUB_EV_FILEMNG_SCAN_FAIL:
        FM_LOG_E("scan failed");
        break;
    case EVENTHUB_EV_FILEMNG_SPACE_FULL:
        FM_LOG_W("space full (loop cover active / rec may fail soon)");
        break;
    case EVENTHUB_EV_FILEMNG_SPACE_ENOUGH:
        FM_LOG_I("space enough again");
        break;
    case EVENTHUB_EV_FILEMNG_REPAIR_BEGIN:
        FM_LOG_I("repair begin");
        break;
    case EVENTHUB_EV_FILEMNG_REPAIR_END:
        FM_LOG_I("repair end");
        break;
    case EVENTHUB_EV_FILEMNG_REPAIR_FAILED:
        FM_LOG_E("repair failed: %s", event->payload);
        break;
    case EVENTHUB_EV_FILEMNG_UNIDENTIFICATION:
        FM_LOG_W("unidentified files detected");
        break;

    default:
        break;
    }

    return 0;
}

/* ============================ 对外接口 ============================ */

int filemng_ctrl_init(void)
{
    static const eventhub_event_id_t sub_events[] = {
        EVENTHUB_EV_SD_INSERT,
        EVENTHUB_EV_SD_REMOVE,
        EVENTHUB_EV_RECMNG_FILE_END,
        EVENTHUB_EV_RECMNG_MANUAL_SPLIT_FILE_END,
        EVENTHUB_EV_FILEMNG_SCAN_COMPLETED,
        EVENTHUB_EV_FILEMNG_SCAN_FAIL,
        EVENTHUB_EV_FILEMNG_SPACE_FULL,
        EVENTHUB_EV_FILEMNG_SPACE_ENOUGH,
        EVENTHUB_EV_FILEMNG_REPAIR_BEGIN,
        EVENTHUB_EV_FILEMNG_REPAIR_END,
        EVENTHUB_EV_FILEMNG_REPAIR_FAILED,
        EVENTHUB_EV_FILEMNG_UNIDENTIFICATION,
    };
    int ret;
    size_t i;

    if (s_inited)
    {
        FM_LOG_W("filemng_ctrl already inited");
        return 0;
    }

    /* 1. SDK 事件已由 eventhub_app_init 统一注册（g_event_table），此处调用
     * SS_FILEMNG_RegisterEvent() 仅作兼容占位（函数体为空壳） */
    ret = SS_FILEMNG_RegisterEvent();
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_RegisterEvent failed: 0x%08x", ret);
        return -1;
    }

    /* 2. 初始化请求信号量（pshared=0 线程内用） */
    if (sem_init(&s_reqSem, 0, 0) != 0)
    {
        FM_LOG_E("sem_init failed: %d", errno);
        return -1;
    }

    /* 3. 启动工作线程（挂载编排/拔卡处理串行执行） */
    s_quit = 0;
    if (pthread_create(&s_workTid, NULL, filemng_work_thread, NULL) != 0)
    {
        FM_LOG_E("create work thread failed: %d", errno);
        (void)sem_destroy(&s_reqSem);
        return -1;
    }

    /* 4. 建立事件桥（异步订阅） */
    ret = eventhub_create_subscriber("filemng_bridge", EVENTHUB_DELIVER_ASYNC, filemng_bridge_handler, NULL, &s_sub);
    if (ret != EVENTHUB_OK)
    {
        FM_LOG_E("create bridge subscriber failed: %d", ret);
        goto FAIL;
    }
    for (i = 0; i < sizeof(sub_events) / sizeof(sub_events[0]); i++)
    {
        ret = eventhub_subscribe(s_sub, sub_events[i]);
        if (ret != EVENTHUB_OK)
        {
            FM_LOG_E("subscribe event 0x%08x failed: %d", sub_events[i], ret);
            (void)eventhub_destroy_subscriber(s_sub);
            goto FAIL;
        }
    }

    s_inited = 1;
    FM_LOG_I("filemng_ctrl init ok (mnt=%s)", STORAGE_CTRL_MNT_PATH);
    return 0;

FAIL:
    s_quit = 1;
    (void)sem_post(&s_reqSem);
    (void)pthread_join(s_workTid, NULL);
    (void)sem_destroy(&s_reqSem);
    return -1;
}

void filemng_ctrl_uninit(void)
{
    if (!s_inited)
    {
        return;
    }

    (void)eventhub_destroy_subscriber(s_sub);

    s_quit = 1;
    (void)sem_post(&s_reqSem);
    (void)pthread_join(s_workTid, NULL);
    (void)sem_destroy(&s_reqSem);

    /* 卡仍在位时礼貌逆使能（拔卡态 SDK 侧本就不可用，失败不阻断退出） */
    if (s_diskReady)
    {
        s_diskReady = 0;
        td_s32 ret = SS_FILEMNG_SetDiskState(TD_FALSE);
        if (ret != TD_SUCCESS)
        {
            FM_LOG_W("SetDiskState(FALSE) on uninit: 0x%08x", ret);
        }
    }
    (void)SS_FILEMNG_Deinit();

    s_inited = 0;
    FM_LOG_I("filemng_ctrl uninit");
}

int filemng_ctrl_is_ready(void)
{
    return s_diskReady ? 1 : 0;
}

int filemng_ctrl_gen_rec_name(char *out, int outLen)
{
    if (out == NULL || outLen <= 0)
    {
        return -1;
    }
    if (!s_diskReady)
    {
        FM_LOG_E("filemng not ready, cannot gen rec name");
        return -1;
    }

    OT_FILEMNG_FileObjNames objNames;
    (void)memset(&objNames, 0, sizeof(objNames));
    td_s32 ret = SS_FILEMNG_GenerateFileName(OT_DTCF_FILE_TYPE_MP4, DTCF_DIR_NORM_FRONT, TD_FALSE, &objNames);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("GenerateFileName failed: 0x%08x", ret);
        return -1;
    }
    /* 单摄单文件：录像对象仅主文件（SUB 目录名未配置，fileCnt 恒为 1） */
    if (objNames.fileCnt < 1 || objNames.filename[0][0] == '\0')
    {
        FM_LOG_E("GenerateFileName returned empty name (cnt=%u)", objNames.fileCnt);
        return -1;
    }
    if (strnlen(objNames.filename[0], sizeof(objNames.filename[0])) >= (size_t)outLen)
    {
        FM_LOG_E("name too long for out buffer: %d", outLen);
        return -1;
    }
    (void)snprintf(out, outLen, "%s", objNames.filename[0]);
    return 0;
}

void filemng_ctrl_list_files(int maxLines)
{
    OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT] = {DTCF_DIR_NORM_FRONT, DTCF_DIR_PHOTO_FRONT};
    td_u32 fileObjCnt = 0;
    td_s32 ret;

    if (!s_diskReady)
    {
        FM_LOG_W("filemng not ready (sd not mounted?)");
        return;
    }
    if (maxLines <= 0)
    {
        maxLines = FM_LIST_DEFAULT_MAX;
    }

    /* 重扫并收敛搜索范围（内部 SS_DTCF_Scan）。两个计数语义不同：
     * fileObjCnt=卡上实况（含录制中未登记文件），GetFileObjCnt=totalObjCnt
     * （已登记数，FILE_END AddFile 才更新）——GetFileByIndex 越界校验用的是
     * 后者，遍历上限必须取登记数，否则录制中会误报尾部 EINVAL */
    ret = SS_FILEMNG_SetSearchScope(dirs, 2, &fileObjCnt);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SetSearchScope failed: 0x%08x", ret);
        return;
    }
    td_u32 regCnt = 0;
    ret = SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FILE_TYPE_BUTT, &regCnt);
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("GetFileObjCnt failed: 0x%08x", ret);
        return;
    }
    FM_LOG_I("disk files: %u, registered: %u", fileObjCnt, regCnt);
    if (fileObjCnt > regCnt)
    {
        FM_LOG_W("%u file(s) pending registration (recording in progress?)", fileObjCnt - regCnt);
    }

    td_u32 shown = (regCnt > (td_u32)maxLines) ? (td_u32)maxLines : regCnt;
    for (td_u32 i = 0; i < shown; i++)
    {
        td_char path[OT_APPCOMM_MAX_PATH_LEN];
        ret = SS_FILEMNG_GetFileByIndex(i, path, sizeof(path));
        if (ret != TD_SUCCESS)
        {
            FM_LOG_E("GetFileByIndex %u failed: 0x%08x", i, ret);
            break;
        }
        FM_LOG_I("[%u] %s", i, path);
    }
    if (regCnt > shown)
    {
        FM_LOG_I("... (%u more)", regCnt - shown);
    }
}

int filemng_ctrl_repair_now(void)
{
    if (!s_diskReady)
    {
        FM_LOG_W("filemng not ready (need SetDiskState(TRUE) first)");
        return -1;
    }
    td_s32 ret = SS_FILEMNG_Repair();
    if (ret != TD_SUCCESS)
    {
        FM_LOG_E("SS_FILEMNG_Repair failed: 0x%08x", ret);
        return -1;
    }
    FM_LOG_I("manual repair done");
    return 0;
}

int filemng_ctrl_loop_del_cb(const char *filename)
{
    if (filename == NULL || filename[0] == '\0')
    {
        FM_LOG_E("loop del: bad filename");
        return -1;
    }
    if (remove(filename) != 0)
    {
        FM_LOG_E("loop del %s failed", filename);
        return -1;
    }
    FM_LOG_I("loop overwritten file removed: %s", filename);
    /* 列表变化（arg1=1 删除）通知 UI/相册；回调在 recordmng 线程，派发为异步 */
    (void)eventhub_publish_simple(EVENTHUB_EV_FILE_LIST_CHANGED, 1, 0, filename, (uint32_t)strlen(filename) + 1);
    return 0;
}
