/**
 * @file    sysctrl_ui.h
 * @brief   系统控制：子码流取帧推流到 UI（NV12 -> ui_video_refresh -> LCD）
 *
 * 架构定位：
 *   本模块自建取帧线程，拉模式从 xrs_media 取 240x320 NV12 帧推给 UI
 *   框架做视频底图，UI 合成整帧 RGB565 后经 main 注入的 lcd_flush 送 LCD。
 */

#ifndef __SYSCTRL_UI_H__
#define __SYSCTRL_UI_H__

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化系统控制模块（创建 UI 推流常驻取帧线程，线程待命不推流）
 * @return 0 成功，-1 失败（线程创建失败）
 * @note   需在 Xrs_Sdk_Init() 之后调用（媒体通路已建立）；重复调用安全
 */
int sysctrl_ui_init(void);

/**
 * @brief  反初始化系统控制模块（停止推流并销毁线程）
 * @note   本函数最长阻塞约一个取帧超时周期(100ms)，无上限阻塞
 */
void sysctrl_ui_uninit(void);

/**
 * @brief  开始推流到 UI：唤醒待命线程，从 xrs_media 拉取 NV12 推给 UI
 * @return 0 成功，-1 失败（未初始化）；重复调用安全
 * @note   需在 ui_main_start() 之后调用
 */
int sysctrl_ui_start_pushstream(void);

/**
 * @brief  停止推流到 UI：线程回到待命（不销毁，可再次 start）
 * @note   线程在取帧阻塞中时，最迟约一个取帧超时周期(100ms)后停喂
 */
void sysctrl_ui_stop_pushstream(void);

#ifdef __cplusplus
}
#endif

#endif /* __SYSTEM_CTRL_H__ */
