/**
 * @file    eventhub_shim.c
 * @brief   海思 HiXuanyuan SDK 组件事件接口（SS_EVTHUB_*）到自有 eventhub 的翻译层
 *
 * 设计原因：
 *   移植的 SDK 组件（recordmng/storagemng/filemng）内部使用 ss_eventhub.h 的
 *   SS_EVTHUB_* 接口发布事件。SDK 配套的 libeventhub.a 是预编译库，不可修复、
 *   不可审计；而本工程的 eventhub 模块已完成同类缺陷加固（payload 钳制、幂等
 *   初始化、订阅者世代号防复用）。因此不链接 SDK 库，由本文件以自有 hub 实现
 *   SDK 符号，全部 SDK 组件事件统一收敛到单一事件总线。
 *
 * 兼容性约定（与 SDK ss_eventhub.h 逐项对齐，来源版本 V100R003C00SPC010）：
 *   1. 结构体布局按 SDK 头文件字段顺序硬编码，链接按符号名匹配；
 *      若 SDK 升级修改了 ss_eventhub.h 的结构定义，必须 diff 同步本文件；
 *   2. SDK 事件 ID（OT_APPCOMM_EVENTID_BASE=0x10000000，值域 0x1000xxxx）与
 *      本工程业务域（模块号 0x01~0x08）高 8 位天然不冲突，直接透传不映射；
 *   3. SDK 的 OT_EVENT_S 无负载长度字段，按满载荷 EVENTHUB_PAYLOAD_MAX
 *      拷贝，消费方按事件语义自行解析有效长度；
 *   4. 当前 SDK 组件仅使用 Register/Publish 两个接口，其余接口按 SDK 头文件
 *      语义全量实现，防止后续升级引用缺符号。
 *
 * 风险与注意事项：
 *   - SS_EVTHUB_Init 幂等（转发到 eventhub_app_init），SDK 组件与本工程 main
 *     的初始化顺序无关紧要；
 *   - SS_EVTHUB_Deinit 不做任何事：hub 生命周期归本工程 app 统一管理，禁止
 *     SDK 组件单方面摧毁事件总线（对应 SDK 原实现的重复 init 摧毁缺陷）。
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "eventhub.h"
#include "eventhub_app.h"

/* ============================ SDK 类型镜像（勿改字段顺序） ============================ */

/** SDK OT_EVENT_S 镜像，来源 ss_eventhub.h（EVENT_PAYLOAD_LEN=512） */
typedef struct
{
    uint32_t event_id;     /* OT_EVENT_ID */
    int32_t arg1;
    int32_t arg2;
    int32_t s32Result;
    uint64_t u64CreateTime;
    char aszPayload[512];  /* EVENT_PAYLOAD_LEN */
} ss_evthub_event_mirror_t;

/** SDK OT_SUBSCRIBER_S 镜像，来源 ss_eventhub.h（OT_EVTHUB_SUBSCRIBE_NAME_LEN=16） */
typedef struct
{
    char azName[16];
    int32_t (*callback)(const ss_evthub_event_mirror_t *event, const void *argv);
    void *argv;
    int32_t bSync; /* td_bool：非 0 同步回调 */
} ss_evthub_subscriber_mirror_t;

/* ============================ 内部辅助 ============================ */

/** CreateSubscriber 输出句柄指向的堆对象：自有订阅者句柄 + SDK 回调信息 */
typedef struct
{
    eventhub_subscriber_t sub;
    ss_evthub_subscriber_mirror_t user;
} ss_evthub_shim_sub_t;

/**
 * @brief  自有 hub 事件 → SDK 事件翻译并回调用户处理函数
 * @param[in] event     自有 hub 事件
 * @param[in] user_data ss_evthub_shim_sub_t
 * @return 0 正常；非 0 仅用于日志统计（与 eventhub_handler_t 约定一致）
 */
static int32_t ss_evthub_shim_handler(const eventhub_event_t *event, void *user_data)
{
    ss_evthub_shim_sub_t *shim_sub = (ss_evthub_shim_sub_t *)user_data;
    ss_evthub_event_mirror_t sdk_event;

    if (shim_sub == NULL || event == NULL)
    {
        return -1;
    }

    (void)memset(&sdk_event, 0, sizeof(sdk_event));
    sdk_event.event_id = event->event_id;
    sdk_event.arg1 = event->arg1;
    sdk_event.arg2 = event->arg2;
    sdk_event.s32Result = event->result;
    sdk_event.u64CreateTime = event->create_time_ms;
    /* SDK 无负载长度字段，满载荷拷贝，消费方按事件语义取有效长度 */
    (void)memcpy(sdk_event.aszPayload, event->payload, sizeof(sdk_event.aszPayload));

    return shim_sub->user.callback(&sdk_event, shim_sub->user.argv);
}

/**
 * @brief  SDK 返回码归一：自有错误码 → 0/非 0（SDK 侧 0 表示成功）
 * @param[in] ret 自有 eventhub 返回码
 * @return 0 成功；-1 失败
 */
static int32_t ss_evthub_shim_retcode(int ret)
{
    return (ret == EVENTHUB_OK) ? 0 : -1;
}

/* ============================ 对外接口（SDK ABI 符号） ============================ */

/**
 * @brief  SDK 初始化入口（幂等，转发到本工程 app 门面初始化）
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_Init(void)
{
    return ss_evthub_shim_retcode(eventhub_app_init());
}

/**
 * @brief  SDK 反初始化入口（有意空实现，见文件头"风险与注意事项"）
 * @return 0 恒定
 */
int32_t SS_EVTHUB_Deinit(void)
{
    return 0;
}

/**
 * @brief  注册 SDK 事件 ID（透传，值域 0x1000xxxx）
 * @param[in] event_id SDK 事件 ID
 * @return 0 成功；-1 失败（含容量满 / 重复注册）
 */
int32_t SS_EVTHUB_Register(uint32_t event_id)
{
    return ss_evthub_shim_retcode(eventhub_register_event(event_id, "sdk_evt"));
}

/**
 * @brief  注销 SDK 事件 ID
 * @param[in] event_id SDK 事件 ID
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_UnRegister(uint32_t event_id)
{
    return ss_evthub_shim_retcode(eventhub_unregister_event(event_id));
}

/**
 * @brief  发布 SDK 事件（OT_EVENT_S → eventhub_event_t 翻译后转发）
 * @param[in] event SDK 事件，函数内拷贝，返回后调用方可释放
 * @return 0 成功；-1 失败（未初始化 / 参数非法 / 队列满——队列满时异步订阅者丢收，
 *         与 SDK 原语义一致，发布方仅按返回码打日志）
 */
int32_t SS_EVTHUB_Publish(const ss_evthub_event_mirror_t *event)
{
    eventhub_event_t hub_event;

    if (event == NULL)
    {
        return -1;
    }

    (void)memset(&hub_event, 0, sizeof(hub_event));
    hub_event.event_id = event->event_id;
    hub_event.arg1 = event->arg1;
    hub_event.arg2 = event->arg2;
    hub_event.result = event->s32Result;
    hub_event.create_time_ms = event->u64CreateTime;
    hub_event.payload_len = EVENTHUB_PAYLOAD_MAX;
    (void)memcpy(hub_event.payload, event->aszPayload, EVENTHUB_PAYLOAD_MAX);

    return ss_evthub_shim_retcode(eventhub_publish(&hub_event));
}

/**
 * @brief  创建 SDK 订阅者（堆上挂自有订阅者句柄与用户回调信息）
 * @param[in]  subscriber   SDK 订阅者描述（名字/回调/argv/同步标志）
 * @param[out] out_handle   输出句柄，供 Subscribe/Destroy 使用
 * @return 0 成功；-1 失败（参数非法 / hub 未初始化 / 订阅者容量满）
 */
int32_t SS_EVTHUB_CreateSubscriber(const ss_evthub_subscriber_mirror_t *subscriber, void **out_handle)
{
    ss_evthub_shim_sub_t *shim_sub = NULL;
    eventhub_deliver_mode_t mode;
    int ret;

    if (subscriber == NULL || out_handle == NULL || subscriber->callback == NULL)
    {
        return -1;
    }

    shim_sub = (ss_evthub_shim_sub_t *)malloc(sizeof(*shim_sub));
    if (shim_sub == NULL)
    {
        EVENT_LOG_E("SS_EVTHUB_CreateSubscriber malloc failed");
        return -1;
    }
    (void)memset(shim_sub, 0, sizeof(*shim_sub));
    shim_sub->user = *subscriber;

    mode = (subscriber->bSync != 0) ? EVENTHUB_DELIVER_SYNC : EVENTHUB_DELIVER_ASYNC;
    ret = eventhub_create_subscriber(subscriber->azName, mode, ss_evthub_shim_handler, shim_sub, &shim_sub->sub);
    if (ret != EVENTHUB_OK)
    {
        EVENT_LOG_E("SS_EVTHUB_CreateSubscriber eventhub_create_subscriber ret=%d", ret);
        free(shim_sub);
        return -1;
    }

    *out_handle = shim_sub;
    return 0;
}

/**
 * @brief  销毁 SDK 订阅者并释放句柄
 * @param[in] handle CreateSubscriber 输出的句柄
 * @return 0 成功；-1 失败（含回调执行中，SDK 侧自行重试）
 */
int32_t SS_EVTHUB_DestroySubscriber(void *handle)
{
    ss_evthub_shim_sub_t *shim_sub = (ss_evthub_shim_sub_t *)handle;
    int ret;

    if (shim_sub == NULL)
    {
        return -1;
    }

    ret = eventhub_destroy_subscriber(shim_sub->sub);
    if (ret != EVENTHUB_OK)
    {
        EVENT_LOG_E("SS_EVTHUB_DestroySubscriber ret=%d", ret);
        return -1;
    }
    free(shim_sub);
    return 0;
}

/**
 * @brief  订阅事件
 * @param[in] handle   订阅者句柄
 * @param[in] event_id SDK 事件 ID
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_Subscribe(void *handle, uint32_t event_id)
{
    ss_evthub_shim_sub_t *shim_sub = (ss_evthub_shim_sub_t *)handle;

    if (shim_sub == NULL)
    {
        return -1;
    }
    return ss_evthub_shim_retcode(eventhub_subscribe(shim_sub->sub, event_id));
}

/**
 * @brief  取消订阅
 * @param[in] handle   订阅者句柄
 * @param[in] event_id SDK 事件 ID
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_UnSubscribe(void *handle, uint32_t event_id)
{
    ss_evthub_shim_sub_t *shim_sub = (ss_evthub_shim_sub_t *)handle;

    if (shim_sub == NULL)
    {
        return -1;
    }
    return ss_evthub_shim_retcode(eventhub_unsubscribe(shim_sub->sub, event_id));
}

/**
 * @brief  查询事件最近一次发布历史（自有 hub → SDK 事件结构翻译）
 * @param[in]  event_id SDK 事件 ID
 * @param[out] event    输出 SDK 事件结构
 * @return 0 成功；-1 失败（参数非法 / 无历史）
 */
int32_t SS_EVTHUB_GetEventHistory(uint32_t event_id, ss_evthub_event_mirror_t *event)
{
    eventhub_event_t hub_event;
    int ret;

    if (event == NULL)
    {
        return -1;
    }

    ret = eventhub_get_event_history(event_id, &hub_event);
    if (ret != EVENTHUB_OK)
    {
        return -1;
    }

    (void)memset(event, 0, sizeof(*event));
    event->event_id = hub_event.event_id;
    event->arg1 = hub_event.arg1;
    event->arg2 = hub_event.arg2;
    event->s32Result = hub_event.result;
    event->u64CreateTime = hub_event.create_time_ms;
    (void)memcpy(event->aszPayload, hub_event.payload, sizeof(event->aszPayload));
    return 0;
}

/**
 * @brief  使能 / 禁止事件派发
 * @param[in] flag 非 0 使能，0 禁止
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_SetEnabled(int32_t flag)
{
    return ss_evthub_shim_retcode(eventhub_set_enabled(flag != 0));
}

/**
 * @brief  查询派发使能状态
 * @param[out] flag 输出使能状态（非 0 使能）
 * @return 0 成功；-1 失败
 */
int32_t SS_EVTHUB_GetEnabled(int32_t *flag)
{
    bool enabled = false;
    int ret;

    if (flag == NULL)
    {
        return -1;
    }
    ret = eventhub_get_enabled(&enabled);
    *flag = enabled ? 1 : 0;
    return ss_evthub_shim_retcode(ret);
}
