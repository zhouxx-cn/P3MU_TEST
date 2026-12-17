/**
 * @file    storage_ctrl.c
 * @brief   SD 卡存储控制门面实现：编排 storagemng 初始化 + SDK 事件翻译桥
 *
 * 设计原因：
 *   SDK storagemng 的设备生命周期事件（0x14 域）与 ThumbCam 业务事件
 *   （0x04 STORAGE 域）是两套体系。本文件建立单一翻译点，HSM/UI 只见
 *   EVENTHUB_EV_SD_*；若未来 SDK 事件语义变化，只改本文件的映射表。
 *
 * 初始化时序（见 storage_ctrl.h 架构定位）：
 *   RegisterEvent（9 个 SDK 事件注册进自有 hub，经 eventhub_shim）
 *   → Create（内部起 mw_devmonitor 检测线程 + devfsm 状态机 + 挂载）
 *   → 事件桥订阅者（异步投递，回调内翻译发布，不阻塞 SDK 检测线程）。
 *
 * 风险与注意事项：
 *   - devPath/挂载点为板级默认值（/dev/mmcblk0p1 + /tmp/app/disk/mmcblk0p1），真机
 *     首测需核对分区节点名（sdinfo/ls /dev/mmcblk*）后调整宏；
 *   - 格式化走 SDK fstool 库级接口（内部可能 execlp 外部 fsck/mkfs 工具，
 *     固件需携带，见 HiXuanyuanSDK/README 已知限制）；
 *   - SS_STORAGEMNG_Create 失败时不回滚 RegisterEvent：事件注册留在 hub
 *     中无副作用（未发布即无历史），简化失败路径。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "storage_ctrl.h"
#include "ss_storagemng.h" /* SDK：SS_STORAGEMNG_* / OT_EVENT_STORAGEMNG_* */

#include "eventhub.h"
#include "eventhub_events.h"
#include "LogManager.h"

/* 本地日志归 SD 模块位（不借用 SYS 位，便于 log_module 单独开关） */
#define ST_LOG_E(format...) LOG_E(LOG_MODULE_SD, format)
#define ST_LOG_W(format...) LOG_W(LOG_MODULE_SD, format)
#define ST_LOG_I(format...) LOG_I(LOG_MODULE_SD, format)

/* ============================ 板级默认配置 ============================ */
/* 真机首测核对：ls /dev/mmcblk* 确认分区节点；mount 确认挂载点 */
#define STORAGE_CTRL_DEV_PATH "/dev/mmcblk0p1"          /* SD 分区节点（storage 组件探测 + 挂载对象） */
#define STORAGE_CTRL_MNT_PATH "/tmp/app/disk/mmcblk0p1" /* 挂载点（录制/拍照落盘根目录） */
#define STORAGE_CTRL_DEV_PORT 0                         /* MCI0：板载 SD 卡槽 */

/* ============================ 内部状态 ============================ */

static int s_inited;                       /* 0 未初始化 / 1 已初始化 */
static eventhub_subscriber_t s_bridge_sub; /* SDK→业务事件桥订阅者 */

/* ============================ 事件翻译桥 ============================ */

/**
 * @brief  SDK storagemng 事件 → ThumbCam 业务事件翻译
 * @param[in] event     自有 hub 事件（0x14 域，经 eventhub_shim 进入）
 * @param[in] user_data 未使用
 * @return 0 始终 0（翻译失败仅记日志，不向 SDK 反馈）
 * @note   异步投递（hub 派发线程）：回调内只做字段搬运与 publish，
 *         无阻塞操作，符合 hub 回调短小约定
 */
static int storage_bridge_handler(const eventhub_event_t *event, void *user_data)
{
    eventhub_event_t ev;
    int ret;

    (void)user_data;

    if (event == NULL)
    {
        ST_LOG_E("bridge got null event");
        return -1;
    }

    switch (event->event_id)
    {
    /* 卡可用：挂载完成 */
    case OT_EVENT_STORAGEMNG_MOUNTED:
        (void)eventhub_event_init(&ev, EVENTHUB_EV_SD_INSERT);
        ev.arg1 = 0;
        ret = eventhub_publish(&ev);
        if (ret != EVENTHUB_OK)
        {
            ST_LOG_E("publish sd.insert failed: %d", ret);
        }
        else
        {
            ST_LOG_I("sd mounted: %s", event->payload);
        }
        break;

    /* 卡拔出：HSM 经 hsm_event.c 桥接停录像/拍照 */
    case OT_EVENT_STORAGEMNG_DEV_UNPLUGED:
        (void)eventhub_event_init(&ev, EVENTHUB_EV_SD_REMOVE);
        ev.arg1 = 0;
        ret = eventhub_publish(&ev);
        if (ret != EVENTHUB_OK)
        {
            ST_LOG_E("publish sd.remove failed: %d", ret);
        }
        else
        {
            ST_LOG_W("sd unplugged: %s", event->payload);
        }
        break;

    /* 错误类：arg1 = SDK 错误码（storagemng 发布时填入 errCode） */
    case OT_EVENT_STORAGEMNG_DEV_ERROR:
    case OT_EVENT_STORAGEMNG_DEV_CONNECT_FAILED:
    case OT_EVENT_STORAGEMNG_FS_CHECK_FAILED:
    case OT_EVENT_STORAGEMNG_FS_EXCEPTION:
    case OT_EVENT_STORAGEMNG_MOUNT_FAILED:
        (void)eventhub_event_init(&ev, EVENTHUB_EV_SD_ERROR);
        ev.arg1 = event->arg1;
        ret = eventhub_publish(&ev);
        if (ret != EVENTHUB_OK)
        {
            ST_LOG_E("publish sd.error failed: %d", ret);
        }
        else
        {
            ST_LOG_W("sd error id=0x%08X code=%d path=%s", event->event_id, event->arg1, event->payload);
        }
        break;

    /* 状态过渡（连接中/文件系统检查中）：仅日志，不产生业务事件 */
    case OT_EVENT_STORAGEMNG_DEV_CONNECTING:
    case OT_EVENT_STORAGEMNG_FS_CHECKING:
        ST_LOG_I("sd transition id=0x%08X path=%s", event->event_id, event->payload);
        break;

    default:
        ST_LOG_W("unknown sdk storage event 0x%08X", event->event_id);
        break;
    }

    return 0;
}

/**
 * @brief  格式化（内部实现，供门面与 RShell 共用）
 * @param[in] mode SDK 格式化模式（OT_FSTOOL_FORMAT_MODE_*）
 * @return 0 成功，-1 失败
 */
static int storage_ctrl_format_mode(int mode)
{
    int ret;

    if (!s_inited)
    {
        ST_LOG_E("format rejected: storage not inited");
        return -1;
    }

    ret = SS_STORAGEMNG_Format(STORAGE_CTRL_MNT_PATH, (OT_FSTOOL_FORMAT_MODE_E)mode);
    if (ret != 0)
    {
        ST_LOG_E("format failed: ret=0x%08X", ret);
        return -1;
    }

    ST_LOG_I("format ok (mode=%d)", mode);
    return 0;
}

/* ============================ 对外接口 ============================ */

int storage_ctrl_init(void)
{
    static const eventhub_event_id_t bridge_events[] = {
        OT_EVENT_STORAGEMNG_DEV_UNPLUGED,       OT_EVENT_STORAGEMNG_DEV_CONNECTING, OT_EVENT_STORAGEMNG_DEV_ERROR,
        OT_EVENT_STORAGEMNG_DEV_CONNECT_FAILED, OT_EVENT_STORAGEMNG_FS_CHECKING,    OT_EVENT_STORAGEMNG_FS_CHECK_FAILED,
        OT_EVENT_STORAGEMNG_FS_EXCEPTION,       OT_EVENT_STORAGEMNG_MOUNTED,        OT_EVENT_STORAGEMNG_MOUNT_FAILED,
    };
    OT_STORAGEMNG_Cfg cfg;
    OT_STORAGEMNG_Callback cb;
    int ret;
    size_t i;

    if (s_inited)
    {
        ST_LOG_W("storage_ctrl already inited");
        return -1;
    }

    /* 1. 注册 SDK 事件（0x14 域 9 个 ID 进自有 hub，经 eventhub_shim 透传） */
    ret = SS_STORAGEMNG_RegisterEvent();
    if (ret != 0)
    {
        ST_LOG_E("SS_STORAGEMNG_RegisterEvent failed: 0x%08X", ret);
        return -1;
    }

    /* 2. 创建存储实例（内部起 mw_devmonitor 线程轮询卡状态 + devfsm 挂载） */
    (void)memset(&cfg, 0, sizeof(cfg));
    (void)memset(&cb, 0, sizeof(cb)); /* formatPreProc 留空：SDK 侧判空安全 */
    (void)snprintf(cfg.mntPath, sizeof(cfg.mntPath), "%s", STORAGE_CTRL_MNT_PATH);
    (void)snprintf(cfg.devPath, sizeof(cfg.devPath), "%s", STORAGE_CTRL_DEV_PATH);
    cfg.mediumType = OT_STORAGEMNG_MEDIUM_TYPE_SD;
    cfg.devPortNo = STORAGE_CTRL_DEV_PORT;

    ret = SS_STORAGEMNG_Create(&cfg, &cb);
    if (ret != 0)
    {
        ST_LOG_E("SS_STORAGEMNG_Create failed: 0x%08X", ret);
        return -1; /* RegisterEvent 的注册保留无副作用，无需回滚 */
    }

    /* 3. 建立事件桥（异步订阅，回调在 hub 派发线程翻译发布） */
    ret = eventhub_create_subscriber("storage_bridge", EVENTHUB_DELIVER_ASYNC, storage_bridge_handler, NULL,
                                     &s_bridge_sub);
    if (ret != EVENTHUB_OK)
    {
        ST_LOG_E("create bridge subscriber failed: %d", ret);
        (void)SS_STORAGEMNG_Destroy(STORAGE_CTRL_MNT_PATH); /* 回滚存储实例 */
        return -1;
    }

    for (i = 0; i < sizeof(bridge_events) / sizeof(bridge_events[0]); i++)
    {
        ret = eventhub_subscribe(s_bridge_sub, bridge_events[i]);
        if (ret != EVENTHUB_OK)
        {
            ST_LOG_E("subscribe sdk event 0x%08X failed: %d", bridge_events[i], ret);
            (void)eventhub_destroy_subscriber(s_bridge_sub); /* 回滚（自动取消已订阅项） */
            (void)SS_STORAGEMNG_Destroy(STORAGE_CTRL_MNT_PATH);
            return -1;
        }
    }

    s_inited = 1;
    ST_LOG_I("storage_ctrl init ok (dev=%s mnt=%s)", STORAGE_CTRL_DEV_PATH, STORAGE_CTRL_MNT_PATH);
    return 0;
}

void storage_ctrl_uninit(void)
{
    int ret;

    if (!s_inited)
    {
        return;
    }

    ret = eventhub_destroy_subscriber(s_bridge_sub);
    if (ret != EVENTHUB_OK)
    {
        ST_LOG_E("destroy bridge subscriber failed: %d", ret);
        /* 继续销毁存储实例，不因订阅者忙而中止退出流程 */
    }

    ret = SS_STORAGEMNG_Destroy(STORAGE_CTRL_MNT_PATH);
    if (ret != 0)
    {
        ST_LOG_E("SS_STORAGEMNG_Destroy failed: 0x%08X", ret);
    }

    s_inited = 0;
    ST_LOG_I("storage_ctrl uninit");
}

int storage_ctrl_format(void)
{
    return storage_ctrl_format_mode(OT_FSTOOL_FORMAT_MODE_ADVANCED);
}

void shell_cmd_sdformat(int argc, char *argv[])
{
    int mode = OT_FSTOOL_FORMAT_MODE_ADVANCED;

    if (argc >= 1)
    {
        mode = atoi(argv[0]);
    }

    if (mode < 0 || mode >= OT_FSTOOL_FORMAT_MODE_BUTT)
    {
        ST_LOG_E("Usage: sdformat [mode]  mode: 0=ADVANCED 1=DISCARD");
        return;
    }

    if (storage_ctrl_format_mode(mode) != 0)
    {
        ST_LOG_E("sdformat failed, check sd status (sdinsert?)");
    }
}
