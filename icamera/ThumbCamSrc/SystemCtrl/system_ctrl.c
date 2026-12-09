#include "system_ctrl.h"
#include "sysctrl_common.h"
#include "watchdog_ctrl.h"
#include "input_key_ctrl.h"

int sysctrl_init(void)
{
    /* 初始化日志级别 */
    init_log_level();

    /* 初始化看门狗 */
    if (watchdog_init() != 0)
    {
        SC_LOG_E("watchdog_init failed");
        return -1;
    }

    /* 初始化输入按键控制 */
    if (input_key_ctrl_init() != 0)
    {
        SC_LOG_E("input_key_ctrl_init failed");
        return -1;
    }

    SC_LOG_I("sysctrl_init ok");
    return 0;
}

void sysctrl_uninit(void)
{
    /* 反初始化输入按键控制 */
    input_key_ctrl_uninit();

    /* 反初始化看门狗 */
    watchdog_uninit();

    SC_LOG_W("sysctrl_uninit ok");
}
