/**
 * @file    eventhub.h
 * @brief   事件路由模块对外唯一接口（纯 C）
 *
 * 职责：为拇指相机各业务模块提供统一的"发布 / 订阅"通道，实现模块间解耦。
 *       业务模块只依赖本头文件，不感知其它模块是否存在。
 *
 * 设计要点：
 *   1. 事件 ID 必须先注册，未注册的事件不允许发布 / 订阅，避免各模块拼写错误；
 *   2. 每个事件保留最近一次历史数据，供"迟到的订阅者"查询最近状态；
 *   3. 两种投递模式：
 *      - EVENTHUB_DELIVER_SYNC ：在发布者线程内直接回调（要求回调短小、不阻塞）；
 *      - EVENTHUB_DELIVER_ASYNC：由 hub 派发线程回调（默认，业务侧推荐）；
 *   4. 回调执行期间不持有 hub 内部锁，回调内允许再次发布事件（不会死锁）；
 *   5. 全部容量固定（静态数组），运行期不做动态内存分配，无碎片风险；
 *   6. 所有接口线程安全；仅 eventhub_deinit() 要求在业务停止后调用。
 *
 * 典型用法：
 * @code
 *   eventhub_app_init();      // main 中一次性初始化并注册全部内置事件
 *
 *   eventhub_subscriber_t sub;
 *   eventhub_create_subscriber("ui", EVENTHUB_DELIVER_ASYNC, on_event, NULL, &sub);
 *   eventhub_subscribe(sub, EVENTHUB_EV_SYS_POWER_ON);
 *
 *   eventhub_event_t ev;
 *   eventhub_event_init(&ev, EVENTHUB_EV_KEY_PRESSED);
 *   ev.arg1 = EVENTHUB_KEY_REC;
 *   eventhub_publish(&ev);
 * @endcode
 */

#ifndef __EVENTHUB_H__
#define __EVENTHUB_H__

#include <stdbool.h>
#include <stdint.h>

#include "LogManager.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* EVENT事件路由模块日志接口 */
#define EVENT_LOG_E(format...) LOG_E(LOG_MODULE_EVENT, format)
#define EVENT_LOG_W(format...) LOG_W(LOG_MODULE_EVENT, format)
#define EVENT_LOG_I(format...) LOG_I(LOG_MODULE_EVENT, format)
#define EVENT_LOG_D(format...) LOG_D(LOG_MODULE_EVENT, format)

/* ============================ 返回码 ============================ */
#define EVENTHUB_OK (0)                  /* 成功 */
#define EVENTHUB_ERR_PARAM (-1)          /* 参数非法 */
#define EVENTHUB_ERR_NOT_INIT (-2)       /* 模块未初始化 */
#define EVENTHUB_ERR_EXIST (-3)          /* 已存在（事件 / 订阅关系重复） */
#define EVENTHUB_ERR_NOT_FOUND (-4)      /* 不存在（事件 / 订阅者无效） */
#define EVENTHUB_ERR_FULL (-5)           /* 容量已满 */
#define EVENTHUB_ERR_NOT_REGISTERED (-6) /* 事件未注册 */
#define EVENTHUB_ERR_QUEUE_FULL (-7)     /* 异步派发队列已满，事件被丢弃 */
#define EVENTHUB_ERR_NO_HISTORY (-8)     /* 该事件暂无历史数据 */
#define EVENTHUB_ERR_BUSY (-9)           /* 回调执行中，不允许销毁订阅者 */
#define EVENTHUB_ERR_INTERNAL (-10)      /* 内部错误（如线程创建失败） */

/* ============================ 容量与限制 ============================ */
/* 128：业务域（0x01~0x08）约 62 项 + SDK 组件域（0x10，经 eventhub_shim 注册）约 30 项，留余量 */
#define EVENTHUB_MAX_EVENTS (128)     /* 可注册事件总数 */
#define EVENTHUB_MAX_SUBSCRIBERS (16) /* 可创建订阅者总数 */
#define EVENTHUB_MAX_SUB_PER_SUB (32) /* 单个订阅者可订阅的事件数 */
#define EVENTHUB_QUEUE_DEPTH (32)     /* 异步派发队列深度 */
#define EVENTHUB_PAYLOAD_MAX (512)    /* 事件负载最大字节数 */
#define EVENTHUB_NAME_MAX (32)        /* 事件名 / 订阅者名最大长度（含结尾 '\0'） */

/* ============================ 类型定义 ============================ */

/** 事件 ID：高 8 位为模块号，低 24 位为模块内序号 */
typedef uint32_t eventhub_event_id_t;

/** 事件 ID 生成宏：module 为模块号，index 为模块内序号 */
#define EVENTHUB_EVENT_ID(module, index) ((((uint32_t)(module)) << 24) | ((uint32_t)(index) & 0x00FFFFFFu))

/** 投递模式 */
typedef enum
{
    EVENTHUB_DELIVER_SYNC = 0,  /* 同步：在发布者线程回调 */
    EVENTHUB_DELIVER_ASYNC = 1, /* 异步：由 hub 派发线程回调 */
} eventhub_deliver_mode_t;

/** 事件负载承载方式：定长数组拷贝，无所有权问题 */
typedef struct
{
    eventhub_event_id_t event_id;          /* 事件 ID */
    int32_t arg1;                          /* 通用参数 1（如按键码 / 电量百分比） */
    int32_t arg2;                          /* 通用参数 2（如长按标志 / 错误码） */
    int32_t result;                        /* 通用结果码 */
    uint64_t create_time_ms;               /* 事件创建时间（CLOCK_MONOTONIC 毫秒） */
    uint32_t payload_len;                  /* 负载实际长度（<= EVENTHUB_PAYLOAD_MAX） */
    uint8_t payload[EVENTHUB_PAYLOAD_MAX]; /* 负载数据 */
} eventhub_event_t;

/** 事件处理回调：返回 0 表示正常处理，非 0 仅用于日志统计 */
typedef int (*eventhub_handler_t)(const eventhub_event_t *event, void *user_data);

/** 订阅者句柄（值传递，非法值为 EVENTHUB_SUB_INVALID） */
typedef struct
{
    uint32_t index;      /* 内部槽位下标 */
    uint32_t generation; /* 世代号，防止销毁后误用 */
} eventhub_subscriber_t;

/** 非法订阅者句柄 */
#define EVENTHUB_SUB_INVALID {0xFFFFFFFFu, 0xFFFFFFFFu}

/* ============================ 生命周期 ============================ */

/**
 * @brief  初始化事件路由模块（单例，重复调用安全）
 * @return EVENTHUB_OK 成功，其它为错误码
 * @note   内部创建唯一的异步派发线程
 */
int eventhub_init(void);

/**
 * @brief  逆初始化：停止派发线程并清空全部注册信息
 * @return EVENTHUB_OK 成功，其它为错误码
 * @note   要求所有业务线程已停止发布事件
 */
int eventhub_deinit(void);

/* ============================ 事件注册 ============================ */

/**
 * @brief  注册一个事件 ID
 * @param[in] event_id 事件 ID
 * @param[in] name     事件名（仅用于日志，可为 NULL）
 * @return EVENTHUB_OK 成功；EVENTHUB_ERR_EXIST 已注册；其它为错误码
 */
int eventhub_register_event(eventhub_event_id_t event_id, const char *name);

/**
 * @brief  注销一个事件 ID（同时清除其历史数据）
 * @param[in] event_id 事件 ID
 * @return EVENTHUB_OK 成功；其它为错误码
 * @note   建议在订阅者取消订阅之后再注销
 */
int eventhub_unregister_event(eventhub_event_id_t event_id);

/* ============================ 发布 ============================ */

/**
 * @brief  发布一个事件
 * @param[in] event 事件内容（函数内完成拷贝，返回后调用方可立即释放）
 * @return EVENTHUB_OK 成功；EVENTHUB_ERR_QUEUE_FULL 部分异步订阅者未收到；
 *         EVENTHUB_ERR_PARAM 参数非法（含 payload_len 超过 EVENTHUB_PAYLOAD_MAX 的事件）；
 *         其它为错误码
 */
int eventhub_publish(const eventhub_event_t *event);

/**
 * @brief  发布一个带简单负载的事件（等价于 eventhub_init + publish）
 * @param[in] event_id    事件 ID
 * @param[in] arg1        通用参数 1
 * @param[in] arg2        通用参数 2
 * @param[in] payload     负载数据，可为 NULL
 * @param[in] payload_len 负载长度，超过 EVENTHUB_PAYLOAD_MAX 会截断
 * @return 同 eventhub_publish()
 */
int eventhub_publish_simple(eventhub_event_id_t event_id, int32_t arg1, int32_t arg2, const void *payload,
                            uint32_t payload_len);

/* ============================ 订阅者 ============================ */

/**
 * @brief  创建订阅者
 * @param[in]  name        订阅者名（仅用于日志，可为 NULL）
 * @param[in]  mode        投递模式
 * @param[in]  handler     事件处理回调，不可为 NULL
 * @param[in]  user_data   透传给回调的私有数据，可为 NULL
 * @param[out] out_sub     输出的订阅者句柄
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_create_subscriber(const char *name, eventhub_deliver_mode_t mode, eventhub_handler_t handler,
                               void *user_data, eventhub_subscriber_t *out_sub);

/**
 * @brief  销毁订阅者（自动取消其全部订阅）
 * @param[in] sub 订阅者句柄
 * @return EVENTHUB_OK 成功；EVENTHUB_ERR_BUSY 该订阅者的回调正在执行中
 * @note   不允许在自己的回调里销毁自己
 */
int eventhub_destroy_subscriber(eventhub_subscriber_t sub);

/**
 * @brief  订阅一个事件
 * @param[in] sub      订阅者句柄
 * @param[in] event_id 事件 ID（必须已注册）
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_subscribe(eventhub_subscriber_t sub, eventhub_event_id_t event_id);

/**
 * @brief  取消订阅一个事件
 * @param[in] sub      订阅者句柄
 * @param[in] event_id 事件 ID
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_unsubscribe(eventhub_subscriber_t sub, eventhub_event_id_t event_id);

/* ============================ 历史与开关 ============================ */

/**
 * @brief  查询某事件最近一次发布的历史数据
 * @param[in]  event_id 事件 ID
 * @param[out] out_event 输出的历史事件
 * @return EVENTHUB_OK 成功；EVENTHUB_ERR_NO_HISTORY 该事件尚未发布过
 */
int eventhub_get_event_history(eventhub_event_id_t event_id, eventhub_event_t *out_event);

/**
 * @brief  使能 / 禁止事件派发
 * @param[in] enabled true 使能，false 禁止
 * @return EVENTHUB_OK 成功，其它为错误码
 * @note   禁止期间发布的事件直接丢弃，不产生历史记录
 */
int eventhub_set_enabled(bool enabled);

/**
 * @brief  查询当前是否使能
 * @param[out] out_enabled 输出使能状态
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_get_enabled(bool *out_enabled);

/* ============================ 辅助接口 ============================ */

/**
 * @brief  初始化一个事件结构（清零并写入事件 ID）
 * @param[out] event    事件结构
 * @param[in]  event_id 事件 ID
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_event_init(eventhub_event_t *event, eventhub_event_id_t event_id);

/**
 * @brief  向事件中写入负载数据（自动处理长度截断）
 * @param[in,out] event 事件结构
 * @param[in]     data  数据指针，可为 NULL（此时只清空负载长度）
 * @param[in]     len  数据长度
 * @return EVENTHUB_OK 成功，其它为错误码
 */
int eventhub_event_set_payload(eventhub_event_t *event, const void *data, uint32_t len);

/**
 * @brief  读取事件负载（只读指针）
 * @param[in] event 事件结构
 * @return 负载数据指针（无负载时返回 NULL）
 */
const void *eventhub_event_get_payload(const eventhub_event_t *event);

/**
 * @brief  获取事件负载的可写指针（供需要就地修改负载的场合使用）
 * @param[in,out] event 事件结构
 * @return 负载数据指针（无负载时返回 NULL）
 */
void *eventhub_event_get_payload_mut(eventhub_event_t *event);

#ifdef __cplusplus
}
#endif

#endif /* __EVENTHUB_H__ */
