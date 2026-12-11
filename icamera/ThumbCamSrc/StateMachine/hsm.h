/**
 * @file    hsm.h
 * @brief   Hierarchical state machines for designing event-driven systems.
 * @copyright  (c) 2024, yezenghui, <y956370541@163.com>
 * @license MIT
 * @note    本文件基于开源 HSM 框架（MIT，https://github.com/Ye-Zenghui/hsm）拷贝适配，改动点：
 *          1. HSM_ASSERT 由 while(1) 死循环改为可覆盖的日志宏（量产安全）；
 *          2. 注释转 UTF-8。
 *          其余逻辑与原版保持一致，勿随意改动引擎行为。
 *          屏保是"信号"（screen_off 标志）不是状态，引擎不需要任何叠加态扩展，
 *          勿再往引擎里加 HSM_TRAN_KEEP / HSM_RESUME 之类的魔改。
 */

#ifndef __HSM_H__
#define __HSM_H__
#include "stdint.h"
#include "stdbool.h"
#include "stddef.h"
#include "stdio.h"
#ifdef __cplusplus
extern "C"
{
#endif

/*状态机支持的最大嵌套层数*/
#define HSM_MAX_LEVEL 10

/*前置声明*/
typedef struct hsm hsm_t;
typedef struct hsm_obj hsm_obj_t;

/*状态机默认事件信号*/
enum
{
    HSM_ENTRY_SIG = -5, //进入事件信号，进入状态时执行触发一次,内部信号
    HSM_EXIT_SIG = -4,  //退出事件信号,退出状态时触发一次，内部信号
    HSM_INIT_SIG = -3,  //初始化事件，内部信号
    //
    HSM_CYCLE_SIG = -2, //周期事件信号，需用户自行触发
    //
    HSM_DEF_SIG = -1,
    //用户自定义事件在外部定义，需大于HSM_DEF_SIG
};
typedef int HSM_SIG_T;

/*状态机事件结构体*/
typedef struct
{
    HSM_SIG_T sig; //信号
    void *param;   //事件参数
} hsm_event_t;

/*状态机事件处理函数返回值*/
typedef enum
{
    HSM_RET_HANDLED,   //事件已处理，不再向上传播到父状态
    HSM_RET_UNHANDLED, //事件继续向上传播给父状态
    HSM_RET_TRAN,      //状态转换（退出源状态链 + 进入目标状态链）
} HSM_RET_T;

typedef struct hsm_obj
{
    hsm_t *current;
    hsm_t *last;
} hsm_obj_t;

/*状态函数类型*/
typedef HSM_RET_T (*state_func_t)(hsm_obj_t *me, hsm_event_t *e);

typedef struct hsm
{
    const char *name;
    const struct hsm *parent;
    state_func_t state_func;
} hsm_t;

/*状态机事件处理结果*/
#define HSM_HANDLED() (HSM_RET_HANDLED)
#define HSM_UNHANDLED() (HSM_RET_UNHANDLED)
/* 常规跳转。注意自跳转语义：target == 当前状态时引擎不发送 EXIT/ENTRY
 * （经典 HSM 语义是退出再重入），需要重置场景请自行先跳到中间状态。 */
#define HSM_TRAN(target)                                                                                               \
    (((hsm_obj_t *)(me))->last = ((hsm_obj_t *)(me))->current, ((hsm_obj_t *)(me))->current = (target), HSM_RET_TRAN)

#define HSM_STATE_FUNC(func) (state_func_t)(func)

/* 断言：默认仅打印日志（原版为 while(1) 死循环，量产不安全）。
 * 业务侧可在编译选项中自定义覆盖，例如接入 DVR_SDK 日志模块。 */
#ifndef HSM_ASSERT
#define HSM_ASSERT(cond)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "[HSM][ASSERT] %s failed at %s:%d\n", #cond, __FILE__, __LINE__);                          \
        }                                                                                                              \
    } while (0)
#endif

#if defined(__CC_ARM)
#define __STATIC_INLINE static __inline
#else
#define __STATIC_INLINE static inline
#endif

/* 注意：内部使用 static 事件缓存，仅允许在 HFSM 单线程（派发线程）上下文中使用。
 * 多线程投递事件请使用上层封装的消息队列接口（见 thumcam_hsm.h）。 */
__STATIC_INLINE hsm_event_t *hsm_event_make(HSM_SIG_T sig, void *param)
{
    static hsm_event_t _event = {0, NULL};
    _event.sig = sig;
    _event.param = param;
    return &_event;
}

/*顶层状态声明*/
extern const hsm_t top_state;

void hsm_init(hsm_obj_t *me, hsm_t *init_state);
void hsm_dispatch(hsm_obj_t *me, hsm_event_t *e);
bool hsm_is_child(const hsm_t *parent, const hsm_t *child);

#ifdef __cplusplus
}
#endif
#endif
