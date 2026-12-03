/**
 * @file    eventhub.c
 * @brief   事件路由模块实现（纯 C，仅依赖 pthread 与 PUB/LogManager）
 *
 * 内部结构：
 *   - 事件表 g_events[]   ：已注册事件 + 每个事件最近一次历史数据
 *   - 订阅表 g_subs[]     ：订阅者（回调、投递模式、订阅列表）
 *   - 异步队列 g_queue[]  ：环形队列，由唯一的派发线程消费
 *   - 全局锁 g_lock       ：保护上述全部结构
 *
 * 线程模型：
 *   - 发布者线程：eventhub_publish() 同步回调 SYNC 订阅者；ASYNC 订阅者入队；
 *   - 派发线程  ：从队列取出事件，异步回调 ASYNC 订阅者；
 *   - 回调执行期间不持有 g_lock，因此回调内可再次发布事件。
 */

#include <pthread.h>
#include <string.h>

#include "eventhub.h"
#include "global_macro.h"

/* ============================ 内部数据结构 ============================ */

typedef struct
{
    bool used;
    eventhub_event_id_t event_id;
    char name[EVENTHUB_NAME_MAX];
    bool has_history;
    eventhub_event_t history;
} eventhub_event_entry_t;

typedef struct
{
    bool used;
    uint32_t generation; /* 每次分配自增，用于识别失效句柄 */
    char name[EVENTHUB_NAME_MAX];
    eventhub_handler_t handler;
    void *user_data;
    eventhub_deliver_mode_t mode;
    eventhub_event_id_t events[EVENTHUB_MAX_SUB_PER_SUB];
    int event_count;
    int in_callback; /* 正在执行回调的次数，防止回调期间被销毁 */
} eventhub_sub_entry_t;

/** 一次发布的目标订阅者快照 */
typedef struct
{
    uint32_t index;
    uint32_t generation;
    eventhub_handler_t handler;
    void *user_data;
} eventhub_target_t;

typedef struct
{
    eventhub_event_t event;
    int target_count;
    eventhub_target_t targets[EVENTHUB_MAX_SUBSCRIBERS];
} eventhub_queue_item_t;

/* ============================ 全局状态 ============================ */

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cond = PTHREAD_COND_INITIALIZER;

static bool g_inited = false;
static bool g_enabled = true;
static bool g_thread_stop = false;
static pthread_t g_dispatch_thread;

static eventhub_event_entry_t g_events[EVENTHUB_MAX_EVENTS];
static eventhub_sub_entry_t g_subs[EVENTHUB_MAX_SUBSCRIBERS];
static eventhub_queue_item_t g_queue[EVENTHUB_QUEUE_DEPTH];

/* 全局世代号计数器：跨槽位复用与 init/deinit 生命周期单调递增，
 * 保证任意时刻创建的句柄世代号唯一，旧周期句柄不会命中新订阅者 */
static uint32_t g_generation = 0;

static int g_q_head = 0;
static int g_q_tail = 0;
static int g_q_count = 0;

/* ============================ 内部辅助（调用方须持有 g_lock） ============================ */

static int eventhub_find_event(eventhub_event_id_t event_id)
{
    int i = 0;
    for (i = 0; i < EVENTHUB_MAX_EVENTS; i++)
    {
        if (g_events[i].used && (g_events[i].event_id == event_id))
        {
            return i;
        }
    }
    return -1;
}

static int eventhub_find_free_event(void)
{
    int i = 0;
    for (i = 0; i < EVENTHUB_MAX_EVENTS; i++)
    {
        if (!g_events[i].used)
        {
            return i;
        }
    }
    return -1;
}

static int eventhub_find_sub(uint32_t index, uint32_t generation)
{
    if (index >= EVENTHUB_MAX_SUBSCRIBERS)
    {
        return -1;
    }
    if (!g_subs[index].used || (g_subs[index].generation != generation))
    {
        return -1;
    }
    return (int)index;
}

static bool eventhub_sub_has_event(const eventhub_sub_entry_t *sub, eventhub_event_id_t event_id)
{
    int i = 0;
    for (i = 0; i < sub->event_count; i++)
    {
        if (sub->events[i] == event_id)
        {
            return true;
        }
    }
    return false;
}

/** 安全拷贝名字（不依赖 strncpy 的截断语义，避免编译告警） */
static void eventhub_copy_name(char *dst, size_t dst_size, const char *src)
{
    size_t i = 0;

    if (dst == NULL || dst_size == 0)
    {
        return;
    }

    if (src == NULL)
    {
        dst[0] = '\0';
        return;
    }

    for (i = 0; ((i + 1) < dst_size) && (src[i] != '\0'); i++)
    {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static void eventhub_sub_remove_event(eventhub_sub_entry_t *sub, eventhub_event_id_t event_id)
{
    int i = 0;
    for (i = 0; i < sub->event_count; i++)
    {
        if (sub->events[i] == event_id)
        {
            memmove(&sub->events[i], &sub->events[i + 1],
                    (size_t)(sub->event_count - i - 1) * sizeof(eventhub_event_id_t));
            sub->event_count--;
            return;
        }
    }
}

static void eventhub_queue_push(const eventhub_queue_item_t *item)
{
    g_queue[g_q_tail] = *item;
    g_q_tail = (g_q_tail + 1) % EVENTHUB_QUEUE_DEPTH;
    g_q_count++;
}

static bool eventhub_queue_pop(eventhub_queue_item_t *out_item)
{
    if (g_q_count <= 0)
    {
        return false;
    }
    *out_item = g_queue[g_q_head];
    g_q_head = (g_q_head + 1) % EVENTHUB_QUEUE_DEPTH;
    g_q_count--;
    return true;
}

/* ============================ 派发线程 ============================ */

/**
 * 执行一次回调（锁外执行）
 * 进入前在锁内校验订阅者是否仍然有效并累加 in_callback，
 * 保证回调执行期间订阅者不会被销毁（销毁接口会因 in_callback>0 返回 BUSY）。
 */
static void eventhub_invoke(uint32_t index, uint32_t generation, eventhub_handler_t handler, void *user_data,
                            const eventhub_event_t *event)
{
    pthread_mutex_lock(&g_lock);
    if (eventhub_find_sub(index, generation) < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    g_subs[index].in_callback++;
    pthread_mutex_unlock(&g_lock);

    if (handler != NULL)
    {
        handler(event, user_data);
    }

    pthread_mutex_lock(&g_lock);
    if (eventhub_find_sub(index, generation) >= 0)
    {
        g_subs[index].in_callback--;
    }
    pthread_mutex_unlock(&g_lock);
}

static void *eventhub_dispatch_thread(void *arg)
{
    PRT_TID_NAME("EventHubDisPatch");
    eventhub_queue_item_t item;

    (void)arg;

    for (;;)
    {
        pthread_mutex_lock(&g_lock);
        while (!g_thread_stop && (g_q_count <= 0))
        {
            pthread_cond_wait(&g_cond, &g_lock);
        }
        if (g_thread_stop)
        {
            pthread_mutex_unlock(&g_lock);
            break;
        }
        eventhub_queue_pop(&item);
        pthread_mutex_unlock(&g_lock);

        int i = 0;
        for (i = 0; i < item.target_count; i++)
        {
            eventhub_target_t *target = &item.targets[i];

            /* 订阅者可能在事件入队之后被销毁，由 eventhub_invoke 内部二次校验 */
            eventhub_invoke(target->index, target->generation, target->handler, target->user_data, &item.event);
        }
    }

    return NULL;
}

/* ============================ 生命周期 ============================ */

int eventhub_init(void)
{
    pthread_mutex_lock(&g_lock);
    if (g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_OK;
    }

    memset(g_events, 0, sizeof(g_events));
    memset(g_subs, 0, sizeof(g_subs));
    memset(g_queue, 0, sizeof(g_queue));
    g_q_head = 0;
    g_q_tail = 0;
    g_q_count = 0;
    g_enabled = true;
    g_thread_stop = false;

    if (pthread_create(&g_dispatch_thread, NULL, eventhub_dispatch_thread, NULL) != 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_E("dispatch thread create failed");
        return EVENTHUB_ERR_INTERNAL;
    }

    g_inited = true;
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("eventhub init ok");
    return EVENTHUB_OK;
}

int eventhub_deinit(void)
{
    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_OK;
    }

    g_thread_stop = true;
    pthread_cond_broadcast(&g_cond);
    pthread_mutex_unlock(&g_lock);

    pthread_join(g_dispatch_thread, NULL);

    pthread_mutex_lock(&g_lock);
    g_inited = false;
    g_enabled = true;
    memset(g_events, 0, sizeof(g_events));
    memset(g_subs, 0, sizeof(g_subs));
    memset(g_queue, 0, sizeof(g_queue));
    g_q_head = 0;
    g_q_tail = 0;
    g_q_count = 0;
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("eventhub deinit ok");
    return EVENTHUB_OK;
}

/* ============================ 事件注册 ============================ */

int eventhub_register_event(eventhub_event_id_t event_id, const char *name)
{
    int idx = -1;

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    if (eventhub_find_event(event_id) >= 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_W("event 0x%08x already registered", event_id);
        return EVENTHUB_ERR_EXIST;
    }

    idx = eventhub_find_free_event();
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_E("event table full, register 0x%08x failed", event_id);
        return EVENTHUB_ERR_FULL;
    }

    memset(&g_events[idx], 0, sizeof(g_events[idx]));
    g_events[idx].used = true;
    g_events[idx].event_id = event_id;
    g_events[idx].has_history = false;
    eventhub_copy_name(g_events[idx].name, sizeof(g_events[idx].name), name);
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("event registered 0x%08x (%s)", event_id, (name != NULL) ? name : "-");
    return EVENTHUB_OK;
}

int eventhub_unregister_event(eventhub_event_id_t event_id)
{
    int idx = -1;
    int i = 0;

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    idx = eventhub_find_event(event_id);
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    /* 同步清理所有订阅者对该事件的订阅关系 */
    for (i = 0; i < EVENTHUB_MAX_SUBSCRIBERS; i++)
    {
        if (g_subs[i].used)
        {
            eventhub_sub_remove_event(&g_subs[i], event_id);
        }
    }

    memset(&g_events[idx], 0, sizeof(g_events[idx]));
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("event unregistered 0x%08x", event_id);
    return EVENTHUB_OK;
}

/* ============================ 发布 ============================ */

int eventhub_publish(const eventhub_event_t *event)
{
    eventhub_target_t sync_targets[EVENTHUB_MAX_SUBSCRIBERS];
    eventhub_queue_item_t item;
    int sync_count = 0;
    int eidx = -1;
    int i = 0;
    int ret = EVENTHUB_OK;

    if (event == NULL)
    {
        return EVENTHUB_ERR_PARAM;
    }

    /* 发布接口是信任边界：payload_len 由调用方构造，超限值直接拒绝，
     * 防止伪造长度随事件进入历史/队列后，下游按 payload_len 读取越界 */
    if (event->payload_len > EVENTHUB_PAYLOAD_MAX)
    {
        EVENT_LOG_W("event 0x%08x payload_len %u exceed max %u, rejected", event->event_id, event->payload_len,
                    (uint32_t)EVENTHUB_PAYLOAD_MAX);
        return EVENTHUB_ERR_PARAM;
    }

    memset(sync_targets, 0, sizeof(sync_targets));
    memset(&item, 0, sizeof(item));

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    if (!g_enabled)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_D("hub disabled, drop event 0x%08x", event->event_id);
        return EVENTHUB_OK;
    }

    eidx = eventhub_find_event(event->event_id);
    if (eidx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_W("event 0x%08x not registered, drop", event->event_id);
        return EVENTHUB_ERR_NOT_REGISTERED;
    }

    /* 记录历史（每个事件仅保留最近一次） */
    g_events[eidx].history = *event;
    g_events[eidx].has_history = true;

    /* 收集订阅者快照 */
    for (i = 0; i < EVENTHUB_MAX_SUBSCRIBERS; i++)
    {
        eventhub_sub_entry_t *sub = &g_subs[i];

        if (!sub->used || (sub->handler == NULL))
        {
            continue;
        }
        if (!eventhub_sub_has_event(sub, event->event_id))
        {
            continue;
        }

        if (sub->mode == EVENTHUB_DELIVER_SYNC)
        {
            sync_targets[sync_count].index = (uint32_t)i;
            sync_targets[sync_count].generation = sub->generation;
            sync_targets[sync_count].handler = sub->handler;
            sync_targets[sync_count].user_data = sub->user_data;
            sync_count++;
        }
        else if (item.target_count < EVENTHUB_MAX_SUBSCRIBERS)
        {
            item.targets[item.target_count].index = (uint32_t)i;
            item.targets[item.target_count].generation = sub->generation;
            item.targets[item.target_count].handler = sub->handler;
            item.targets[item.target_count].user_data = sub->user_data;
            item.target_count++;
        }
    }

    /* 异步目标入队 */
    if (item.target_count > 0)
    {
        if (g_q_count >= EVENTHUB_QUEUE_DEPTH)
        {
            ret = EVENTHUB_ERR_QUEUE_FULL;
            EVENT_LOG_W("async queue full, event 0x%08x dropped", event->event_id);
        }
        else
        {
            item.event = *event;
            eventhub_queue_push(&item);
            pthread_cond_signal(&g_cond);
        }
    }
    pthread_mutex_unlock(&g_lock);

    /* 同步回调：锁外执行，回调内可再次发布 */
    for (i = 0; i < sync_count; i++)
    {
        eventhub_invoke(sync_targets[i].index, sync_targets[i].generation, sync_targets[i].handler,
                        sync_targets[i].user_data, event);
    }

    return ret;
}

int eventhub_publish_simple(eventhub_event_id_t event_id, int32_t arg1, int32_t arg2, const void *payload,
                            uint32_t payload_len)
{
    eventhub_event_t event;

    memset(&event, 0, sizeof(event));
    event.event_id = event_id;
    event.arg1 = arg1;
    event.arg2 = arg2;
    eventhub_event_set_payload(&event, payload, payload_len);

    return eventhub_publish(&event);
}

/* ============================ 订阅者 ============================ */

int eventhub_create_subscriber(const char *name, eventhub_deliver_mode_t mode, eventhub_handler_t handler,
                               void *user_data, eventhub_subscriber_t *out_sub)
{
    int idx = -1;
    uint32_t generation = 0;

    if ((handler == NULL) || (out_sub == NULL))
    {
        return EVENTHUB_ERR_PARAM;
    }

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    for (idx = 0; idx < EVENTHUB_MAX_SUBSCRIBERS; idx++)
    {
        if (!g_subs[idx].used)
        {
            break;
        }
    }
    if (idx >= EVENTHUB_MAX_SUBSCRIBERS)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_E("subscriber table full, create failed");
        return EVENTHUB_ERR_FULL;
    }

    /* 世代号取自全局计数器：跨槽位复用与 init/deinit 生命周期均单调递增 */
    generation = ++g_generation;

    memset(&g_subs[idx], 0, sizeof(g_subs[idx]));
    g_subs[idx].used = true;
    g_subs[idx].generation = generation; /* 旧句柄立即失效 */
    g_subs[idx].handler = handler;
    g_subs[idx].user_data = user_data;
    g_subs[idx].mode = mode;
    g_subs[idx].event_count = 0;
    g_subs[idx].in_callback = 0;
    eventhub_copy_name(g_subs[idx].name, sizeof(g_subs[idx].name), name);
    out_sub->index = (uint32_t)idx;
    out_sub->generation = g_subs[idx].generation;
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("subscriber created: %s (idx %d)", (name != NULL) ? name : "-", idx);
    return EVENTHUB_OK;
}

int eventhub_destroy_subscriber(eventhub_subscriber_t sub)
{
    int idx = -1;

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    idx = eventhub_find_sub(sub.index, sub.generation);
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    if (g_subs[idx].in_callback > 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_W("subscriber %s is in callback, destroy rejected", g_subs[idx].name);
        return EVENTHUB_ERR_BUSY;
    }

    /* 清空槽位即可；世代号由全局计数器分配，槽位复用时必得新值，旧句柄自动失效 */
    memset(&g_subs[idx], 0, sizeof(g_subs[idx]));
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("subscriber destroyed (idx %d)", idx);
    return EVENTHUB_OK;
}

int eventhub_subscribe(eventhub_subscriber_t sub, eventhub_event_id_t event_id)
{
    int idx = -1;

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    idx = eventhub_find_sub(sub.index, sub.generation);
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    if (eventhub_find_event(event_id) < 0)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_W("subscribe to unregistered event 0x%08x failed", event_id);
        return EVENTHUB_ERR_NOT_REGISTERED;
    }

    if (eventhub_sub_has_event(&g_subs[idx], event_id))
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_EXIST;
    }

    if (g_subs[idx].event_count >= EVENTHUB_MAX_SUB_PER_SUB)
    {
        pthread_mutex_unlock(&g_lock);
        EVENT_LOG_E("subscriber %s subscription full", g_subs[idx].name);
        return EVENTHUB_ERR_FULL;
    }

    g_subs[idx].events[g_subs[idx].event_count++] = event_id;
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_D("subscriber %s subscribed event 0x%08x", g_subs[idx].name, event_id);
    return EVENTHUB_OK;
}

int eventhub_unsubscribe(eventhub_subscriber_t sub, eventhub_event_id_t event_id)
{
    int idx = -1;

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    idx = eventhub_find_sub(sub.index, sub.generation);
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    if (!eventhub_sub_has_event(&g_subs[idx], event_id))
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    eventhub_sub_remove_event(&g_subs[idx], event_id);
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_D("subscriber %s unsubscribed event 0x%08x", g_subs[idx].name, event_id);
    return EVENTHUB_OK;
}

/* ============================ 历史与开关 ============================ */

int eventhub_get_event_history(eventhub_event_id_t event_id, eventhub_event_t *out_event)
{
    int idx = -1;

    if (out_event == NULL)
    {
        return EVENTHUB_ERR_PARAM;
    }

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }

    idx = eventhub_find_event(event_id);
    if (idx < 0)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_FOUND;
    }

    if (!g_events[idx].has_history)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NO_HISTORY;
    }

    *out_event = g_events[idx].history;
    pthread_mutex_unlock(&g_lock);

    return EVENTHUB_OK;
}

int eventhub_set_enabled(bool enabled)
{
    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }
    g_enabled = enabled;
    pthread_mutex_unlock(&g_lock);

    EVENT_LOG_I("eventhub %s", enabled ? "enabled" : "disabled");
    return EVENTHUB_OK;
}

int eventhub_get_enabled(bool *out_enabled)
{
    if (out_enabled == NULL)
    {
        return EVENTHUB_ERR_PARAM;
    }

    pthread_mutex_lock(&g_lock);
    if (!g_inited)
    {
        pthread_mutex_unlock(&g_lock);
        return EVENTHUB_ERR_NOT_INIT;
    }
    *out_enabled = g_enabled;
    pthread_mutex_unlock(&g_lock);

    return EVENTHUB_OK;
}

/* ============================ 辅助接口 ============================ */

int eventhub_event_init(eventhub_event_t *event, eventhub_event_id_t event_id)
{
    if (event == NULL)
    {
        return EVENTHUB_ERR_PARAM;
    }

    memset(event, 0, sizeof(*event));
    event->event_id = event_id;
    event->create_time_ms = GetSysTickCountMs();

    return EVENTHUB_OK;
}

int eventhub_event_set_payload(eventhub_event_t *event, const void *data, uint32_t len)
{
    if (event == NULL)
    {
        return EVENTHUB_ERR_PARAM;
    }

    if ((data == NULL) || (len == 0))
    {
        event->payload_len = 0;
        return EVENTHUB_OK;
    }

    if (len > EVENTHUB_PAYLOAD_MAX)
    {
        EVENT_LOG_W("payload %u exceed max %u, truncated", len, (uint32_t)EVENTHUB_PAYLOAD_MAX);
        len = EVENTHUB_PAYLOAD_MAX;
    }

    memcpy(event->payload, data, len);
    event->payload_len = len;

    return EVENTHUB_OK;
}

const void *eventhub_event_get_payload(const eventhub_event_t *event)
{
    if ((event == NULL) || (event->payload_len == 0))
    {
        return NULL;
    }
    return event->payload;
}

void *eventhub_event_get_payload_mut(eventhub_event_t *event)
{
    if ((event == NULL) || (event->payload_len == 0))
    {
        return NULL;
    }
    return event->payload;
}
