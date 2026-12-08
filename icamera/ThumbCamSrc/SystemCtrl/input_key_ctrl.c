/**
 * @file    input_key_ctrl.c
 * @brief   物理按键输入控制实现：扫描 → 消抖 → 长/短按判定 → eventhub 发布
 *
 * 样机按键（IPC 三键板，经 xrssdk 板级硬件接口读取，0=按下 1=松开）：
 *   S1 呼叫键 → EVENTHUB_KEY_UP
 *   S2 挂断键 → EVENTHUB_KEY_DOWN
 *   S3 复位键 → EVENTHUB_KEY_OK
 * 真机接入新按键（如电源键）时，在 key_read_hw() 中补一路 GPIO 并映射到
 * EVENTHUB_KEY_* 即可，消抖/长按/发布逻辑复用。
 *
 * 线程模型：单扫描线程轮询（20ms），单键激活模型（同按压时刻只认一个键），
 * 事件经 eventhub_publish_simple() 异步发布，本模块不阻塞等待任何消费者。
 */

#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include "global_macro.h"
#include "LogManager.h"
#include "xrs_halmod.h"

#include "eventhub.h"
#include "eventhub_events.h"
#include "input_key_ctrl.h"

/* 扫描周期与消抖参数 */
#define IKC_SCAN_INTERVAL_MS 20
#define IKC_DEBOUNCE_COUNT 2   /* 连续 2 次采样一致才确认边沿，抗抖 */
#define IKC_LONG_PRESS_MS 2000 /* 长按判定阈值（电源键关机） */

/* XRS_KEY_PRESSED: 0=按下 1=松开 */
#define IKC_KEY_PRESSED 0

#define IKC_LOG_E(format...) LOG_E(LOG_MODULE_SYS, format)
#define IKC_LOG_I(format...) LOG_I(LOG_MODULE_SYS, format)
#define IKC_LOG_D(format...) LOG_D(LOG_MODULE_SYS, format)

static pthread_t s_scan_thread;
static volatile int s_scan_run = 0;
static int s_inited = 0;

/**
 * @brief 板级按键读取：返回当前被按下的 EVENTHUB_KEY_*，无键返回 -1。
 * @note  新增按键在这里扩展映射；返回值只表达"当前电平"，消抖在扫描线程做。
 */
static int key_read_hw(void)
{
    int call = 1, hangup = 1, reset = 1; /* 1=松开 */

    /* S3 复位键 → 确认（OK），优先级最高 */
    if (XRS_OK == Xrs_HalMod_GetResetKeyStatus(&reset) && IKC_KEY_PRESSED == reset)
    {
        return EVENTHUB_KEY_OK;
    }

    /* S1 呼叫键 → 上（UP）；S2 挂断键 → 下（DOWN） */
    if (XRS_OK == Xrs_HalMod_GetCallKeyStatus(&call, &hangup))
    {
        if (IKC_KEY_PRESSED == call)
        {
            return EVENTHUB_KEY_UP;
        }
        if (IKC_KEY_PRESSED == hangup)
        {
            return EVENTHUB_KEY_DOWN;
        }
    }

    /* TODO(业务层): 真机电源键 GPIO 接入后映射 EVENTHUB_KEY_POWER */
    return -1;
}

/** 发布按键事件（arg1 = 键码，arg2 = 0 短按 / 1 长按，仅 PRESSED 有效） */
static void publish_key(int event_id, int code, int long_press)
{
    int ret = eventhub_publish_simple(event_id, code, long_press, NULL, 0);
    if (ret != EVENTHUB_OK)
    {
        IKC_LOG_E("publish key event 0x%08X failed: %d", event_id, ret);
    }
    else
    {
        IKC_LOG_D("key %s code=%d long=%d", (event_id == EVENTHUB_EV_KEY_PRESSED) ? "press" : "release", code,
                  long_press);
    }
}

/* 扫描线程：消抖 + 边沿检测 + 长按判定 */
static void *key_scan_entry(void *arg)
{
    (void)arg;
    PRT_TID_NAME("input_key_ctrl");

    int last_stable = -1;  /* 当前稳定按下的键，-1 = 无 */
    int last_raw = -1;     /* 上一次原始采样 */
    int same_cnt = 0;      /* 连续相同采样计数 */
    long press_ms = 0;     /* 当前按键已按住时长（扫描周期累计） */
    int long_sent = 0;     /* 长按事件是否已发布 */

    while (s_scan_run)
    {
        int raw = key_read_hw();

        /* ---- 采样与消抖 ---- */
        if (raw == last_raw)
        {
            if (same_cnt < IKC_DEBOUNCE_COUNT)
            {
                same_cnt++;
            }
        }
        else
        {
            same_cnt = 0;
            last_raw = raw;
        }

        if (same_cnt < IKC_DEBOUNCE_COUNT || raw == last_stable)
        {
            /* 状态未稳定，或稳定状态无变化：仅累计按住时长 */
            if (last_stable != -1)
            {
                press_ms += IKC_SCAN_INTERVAL_MS;
                if (last_stable == EVENTHUB_KEY_POWER && !long_sent && press_ms >= IKC_LONG_PRESS_MS)
                {
                    /* 电源键长按：到阈值即发布，关机动作立即执行 */
                    long_sent = 1;
                    publish_key(EVENTHUB_EV_KEY_PRESSED, last_stable, 1);
                }
            }
            goto sleep_next;
        }

        /* ---- 稳定状态发生变化 ---- */
        if (last_stable != -1)
        {
            /* 旧键释放 */
            if (last_stable == EVENTHUB_KEY_POWER)
            {
                /* 电源键：短按（未达阈值）在释放时补发，保证长按期间不触发短按动作 */
                if (!long_sent && press_ms < IKC_LONG_PRESS_MS)
                {
                    publish_key(EVENTHUB_EV_KEY_PRESSED, last_stable, 0);
                }
            }
            publish_key(EVENTHUB_EV_KEY_RELEASED, last_stable, 0);
        }
        if (raw != -1)
        {
            /* 新键按下：普通键立即发布（UI 即时响应）；电源键延迟到释放/长按 */
            if (raw != EVENTHUB_KEY_POWER)
            {
                publish_key(EVENTHUB_EV_KEY_PRESSED, raw, 0);
            }
            press_ms = 0;
            long_sent = 0;
        }
        last_stable = raw;

    sleep_next:
        usleep(IKC_SCAN_INTERVAL_MS * 1000);
    }
    return NULL;
}

int input_key_ctrl_init(void)
{
    if (s_inited)
    {
        return 0;
    }
    if (s_scan_run)
    {
        return -1;
    }

    s_scan_run = 1;
    if (pthread_create(&s_scan_thread, NULL, key_scan_entry, NULL) != 0)
    {
        s_scan_run = 0;
        IKC_LOG_E("create key scan thread failed");
        return -1;
    }

    s_inited = 1;
    IKC_LOG_I("input_key_ctrl init ok (S1->UP S2->DOWN S3->OK, power reserved)");
    return 0;
}

void input_key_ctrl_deinit(void)
{
    if (!s_inited)
    {
        return;
    }
    s_scan_run = 0;
    pthread_join(s_scan_thread, NULL);
    s_inited = 0;
    IKC_LOG_I("input_key_ctrl deinit");
}
