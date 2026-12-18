/**
 * @file    hsm_internal.h
 * @brief   HFSM 框架内部结构（仅 hsm.c 与各状态文件
 *          hsm_states_*.c 使用，业务层请勿 include，对外接口一律走
 *          hsm.h）
 */

#ifndef __THUMCAM_HSM_INTERNAL_H__
#define __THUMCAM_HSM_INTERNAL_H__

#include <stdbool.h>
#include <pthread.h>
#include "thumcam_hsm.h"     /* 消息枚举、状态对象声明、公共 API */
#include "eventhub_events.h" /* 事件 ID 与负载定义（USH/KEY/MEDIA 域桥接用） */

/* 消息队列深度：状态机事件频率低（按键/定时器/业务完成），64 足够 */
#define HFSM_QUEUE_DEPTH 64

/* 队列节点：负载值拷贝进 buf（多生产者安全——调用方返回后即可释放原缓冲；
 * 常驻开销 64 × sizeof(hsm_queue_node_t) ≈ 8.7KB 静态内存） */
typedef struct
{
    HSM_SIG_T sig;                      /* 消息信号 */
    uint16_t  len;                      /* 负载字节数，0 表示无负载 */
    uint8_t   buf[HSM_MSG_PAYLOAD_MAX]; /* 负载数据（值拷贝） */
} hsm_queue_node_t;

typedef struct
{
    hsm_obj_t super; /* 必须放第一位（hsm 引擎按基类指针访问） */

    /* ---- 派发线程 ---- */
    volatile bool running; /* 停止标志，配合 mutex/cond 保证可见性 */
    bool started;
    bool inited;       /* 派发线程已完成状态机初始化 */
    hsm_t *init_state; /* 初始状态（派发线程初始化时使用） */
    pthread_t thread;

    /* ---- 消息队列（多生产者单消费者，q_lock 保护；节点值拷贝） ---- */
    hsm_queue_node_t queue[HFSM_QUEUE_DEPTH];
    int q_head;  /* 出队下标 */
    int q_tail;  /* 入队下标 */
    int q_count; /* 当前元素个数 */
    pthread_mutex_t q_lock;
    pthread_cond_t q_cond;    /* 队列非空/超时唤醒 */
    pthread_cond_t init_cond; /* 初始化完成握手 */

    /* ---- 系统定时器（q_lock 保护） ----
     * 超时事件按"截止时刻"周期性重投：到点投递一次，若被当前状态拒绝
     * （如录像态拒绝休眠），下一个周期会自动重新武装，不会永久静默。 */
    int saver_ms;
    int sleep_ms;
    int autooff_ms;
    long long last_activity_ms; /* 最近一次用户活动时刻 */
    long long next_saver_ms;    /* 下次投递 MSG_SAVER_TIMEOUT 的时刻 */
    long long next_sleep_ms;    /* 下次投递 MSG_SLEEP_TIMEOUT 的时刻 */
    long long next_autooff_ms;  /* 下次投递 MSG_AUTO_POWEROFF 的时刻 */
    long long last_tick_ms;     /* 倒计时拍照 tick 计时 */

    /* ---- 倒计时拍照秒数（q_lock 保护；PHOTO_DELAY 进入时读取） ---- */
    int delay_photo_sec;

    /* ---- 工作模式（q_lock 保护） ----
     * 配置数据权威源已收编到 Param（Edvr.cfg 内存树），读写统一走
     * SystemCtrl/param_apply（MSG_CFG_UPDATE → param_apply_set → SYS_CFG_CHANGED 回执），
     * 此处不再保留 cfg_values 第二事实源（防漂移） */
    int work_mode; /* thumcam_work_mode_e */

    /* ---- 状态快照与通知（state_lock 保护 user_cb；两个快照用原子读写） ---- */
    pthread_mutex_t state_lock;
    void (*user_cb)(const char *from, const char *to);
    const hsm_t *last_state; /* 派发线程每次 dispatch 后原子发布叶子状态快照 */
    bool screen_off;         /* 屏保信号（非状态）：true=息屏中，业务状态不退出、
                                     * 录像不中断；派发线程写、任意线程原子读 */
} thumcam_hfsm_t;

/* 框架全局实例（定义在 thumcam_hsm.c，状态文件经此访问倒计时秒数/模式/配置） */
extern thumcam_hfsm_t g_hfsm;

/* 设置工作模式并发布 EVENTHUB_EV_SYS_MODE_CHANGED（定义在 thumcam_hsm.c；
 * 仅状态机内部使用，模式数据与 UI 显示回执由此单点维护） */
void hsm_set_work_mode(thumcam_work_mode_e mode);

/* 发布 OP_REJECTED 回执并吞掉事件（各状态文件共用，定义在 thumcam_hsm.c） */
HSM_RET_T hsm_reject(int32_t ush_event_id, const char *why);

/* MSG_PAGE_BACK 公共落点（定义在 hsm_internal.c）：param 为合法拍摄模式时
 * 同步工作模式，返回应回到的拍摄域组（拍照→PHOTO_GROUP，其余→REC_GROUP）；
 * 供 rec_group/photo_group/playback/setting 的 PAGE_BACK 分支共用。
 * 返回非 const：HSM_TRAN 宏内直接赋值给 current（hsm_t *） */
hsm_t *hsm_page_back_target(intptr_t param);

/* 屏保信号与背光单点（定义在 hsm_internal.c）：
 * 屏保不是状态而是信号——screen_off 标志 + 背光单点，业务状态不跳转。
 * 背光统一由 hsm_update_backlight() 判定：screen_off 或处于 SYS_SLEEP/POWER_OFF 时灭。 */
void hsm_set_screen_off(bool off); /* 设置屏保信号并刷新背光（派发线程上下文调用） */

/* 读取值拷贝事件携带的 int 参数（PostEvent(sig,&v,sizeof(v)：param 指向 int，仅本次派发有效） */
static inline int hsm_int_param(const void *param)
{
    return (param != NULL) ? *(const int *)param : -1;
}
void hsm_update_backlight(void);   /* 按 screen_off + 当前状态重算背光（状态 ENTRY/EXIT 调用） */

#endif /* __THUMCAM_HSM_INTERNAL_H__ */
