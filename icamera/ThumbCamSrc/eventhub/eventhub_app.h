/**
 * @file    eventhub_app.h
 * @brief   事件路由模块对外门面（纯 C）：统一初始化入口
 *
 * 职责：对外提供唯一的事件模块启动 / 停止入口。
 *       eventhub_app_init() 内部完成 hub 初始化，并注册拇指相机全部常用事件；
 *       业务模块只需在 main() 中调用一次 eventhub_app_init()，
 *       之后即可使用 eventhub_events.h 中的事件 ID 发布 / 订阅。
 *
 * 用法：
 * @code
 *   int main(void)
 *   {
 *       eventhub_app_init();   // 初始化事件路由并注册全部常用事件
 *       ...
 *       eventhub_app_deinit(); // 退出前反初始化
 *       return 0;
 *   }
 * @endcode
 */

#ifndef __EVENTHUB_APP_H__
#define __EVENTHUB_APP_H__

#include "eventhub.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化事件路由模块并注册拇指相机全部常用事件
 * @return EVENTHUB_OK 成功，其它为错误码
 * @note   必须在任何事件发布 / 订阅之前调用；重复调用安全（仅首次生效）
 */
int eventhub_app_init(void);

/**
 * @brief  反初始化：注销全部已注册事件并停止派发线程
 * @return EVENTHUB_OK 成功，其它为错误码
 * @note   要求所有业务线程已停止发布事件
 */
int eventhub_app_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* __EVENTHUB_APP_H__ */
