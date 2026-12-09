#ifndef __SYSTEM_CTRL_H__
#define __SYSTEM_CTRL_H__

#ifdef __cplusplus
extern "C"
{
#endif

/*!
*  \brief 设置背光亮度
*  \param level 背光亮度，0-100
*/
int sysctrl_set_backlight_level(int level);

/*!
*  \brief 设置背光使能
*  \param enable 使能状态，0-禁用，1-启用
*/
int sysctrl_set_backlight_enable(int enable);

/*!
*  \brief 初始化系统控制模块
*/
int sysctrl_init(void);

/*!
*  \brief 退出系统控制模块
*/
void sysctrl_uninit(void);

#ifdef __cplusplus
}
#endif

#endif /* __SYSTEM_CTRL_H__ */