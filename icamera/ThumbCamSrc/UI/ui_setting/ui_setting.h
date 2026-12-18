/**
 * @file    ui_setting.h
 * @brief   拇指相机参数设置页：数据模型 + 注册接口。
 *
 * @details
 *  设置项与业务解耦：页面只负责展示/编辑 ui_settings_t；普通项修改经
 *  ui_cam 发布 USH_CFG_UPDATE 意图（状态机是配置权威），可注入的
 *  ui_settings_ops_t 只承担"持久化/格式化/恢复出厂/配网"类动作
 *  （样机用桩）。设置项严格对齐拇指相机：分辨率、循环录像、音频、
 *  时间水印、WiFi 开关、格式化、恢复出厂、WiFi 配网。
 */
#ifndef __UI_SETTING_H__
#define __UI_SETTING_H__

#include "ui_common.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief 录像分辨率档位（主码流）。 */
typedef enum
{
    UI_RES_2304x1296 = 0, /**< 默认，对应主码流 */
    UI_RES_1920x1080,
    UI_RES_1280x720,
    UI_RES_MAX,
} ui_resolution_t;

/** @brief 设置数据模型。 */
typedef struct
{
    ui_resolution_t resolution; /**< 分辨率 */
    uint8_t loop_record;        /**< 循环录像 0/1 */
    uint8_t audio;              /**< 录音 0/1 */
    uint8_t watermark;          /**< 时间水印 0/1 */
    uint8_t wifi_on;            /**< WiFi 开关 0/1（不持久化，重启默认关闭） */
    int language;               /**< UI 语言（ui_lang_id_t，随 save 持久化；choice 项用 int* 访问，须为 int） */
} ui_settings_t;

/** @brief 设置动作钩子（真机注入；样机用桩）。
 *  @note  普通配置项的"生效"走 USH_CFG_UPDATE 意图（状态机裁决）；
 *         格式化/恢复出厂也走 USH 意图（USH_FORMAT_SD/USH_FACTORY_RESET），
 *         本结构只保留持久化与 WiFi 配网钩子。 */
typedef struct
{
    int (*load)(ui_settings_t *out);       /**< 读取持久化设置 */
    int (*save)(const ui_settings_t *in);  /**< 保存设置 */
    int (*wifi_config_start)(void);        /**< 进入 WiFi 配网 */
} ui_settings_ops_t;

/** @brief 注入设置动作实现。 */
void ui_setting_set_ops(const ui_settings_ops_t *ops);

/** @brief 注册设置页。 */
void ui_page_setting_register(void);

#ifdef __cplusplus
}
#endif

#endif /* __UI_SETTING_H__ */
