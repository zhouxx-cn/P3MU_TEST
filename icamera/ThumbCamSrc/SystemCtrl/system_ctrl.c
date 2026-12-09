#include <pthread.h>

#include "system_ctrl.h"
#include "sysctrl_common.h"
#include "watchdog_ctrl.h"
#include "input_key_ctrl.h"
#include "xrs_halmod.h"

/*! 系统控制模块状态 */
typedef struct
{
    pthread_mutex_t stCtrlMtx; /* 保护本结构状态 */
    int backlight_enable;      /* 背光使能 */
    int backlight_level;       /* 背光亮度 */

} SYSCTRL_CTRL_S;

static SYSCTRL_CTRL_S s_stCtrl = {
    .stCtrlMtx = PTHREAD_MUTEX_INITIALIZER, .backlight_enable = 0, .backlight_level = 100};

int sysctrl_set_backlight_enable(int enable)
{
    pthread_mutex_lock(&s_stCtrl.stCtrlMtx);
    if (enable == s_stCtrl.backlight_enable)
    {
        pthread_mutex_unlock(&s_stCtrl.stCtrlMtx);
        return 0;
    }
    s_stCtrl.backlight_enable = enable;

    if (s_stCtrl.backlight_enable == 0)
    {
        Xrs_HalMod_SetBackLightLevel(0);
    }
    else
    {
        Xrs_HalMod_SetBackLightLevel(s_stCtrl.backlight_level);
    }
    pthread_mutex_unlock(&s_stCtrl.stCtrlMtx);
    return 0;
}

int sysctrl_set_backlight_level(int level)
{
    if (level < 0 || level > 100)
    {
        SC_LOG_E("level %d out of range", level);
        return -1;
    }

    pthread_mutex_lock(&s_stCtrl.stCtrlMtx);
    if (s_stCtrl.backlight_level != level)
    {
        s_stCtrl.backlight_level = level;
        Xrs_HalMod_SetBackLightLevel(s_stCtrl.backlight_level);
    }
    pthread_mutex_unlock(&s_stCtrl.stCtrlMtx);
    return 0;
}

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
