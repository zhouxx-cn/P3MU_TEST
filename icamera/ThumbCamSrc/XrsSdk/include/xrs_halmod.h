/**
 * @file xrs_halmod.h
 * @brief xrssdk 板级硬件模块接口
 *
 * 本模块对应基线的 HalMod（板级硬件抽象），只处理**芯片外设**：
 *   IR-Cut、指示灯、补光灯、温度传感器、看门狗、电池/充电、WiFi 支持查询。
 *
 * 与 media 模块的边界：
 *   - halmod：板级外设（IR-Cut / LED / 温度 / 看门狗 ...）
 *   - media ：视频通路（VI / VPSS / VENC）
 *   - audio ：音频通路（AI / AENC）
 *
 * 硬件接口并非所有机型都具备，调用方应容忍 XRS_ERR_UNSUPPORT。
 */
#ifndef __XRS_HALMOD_H__
#define __XRS_HALMOD_H__

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 打开板级硬件模块
 *
 * 对应基线 HalMod_Open + HalMod_Start。机型未配置板级外设时视为成功。
 *
 * @return XRS_OK 成功，其他为错误码
 * @note  重复调用返回 XRS_OK；未打开时其他接口返回 XRS_ERR_NOT_INIT。
 */
int32_t XRS_INTERNAL Xrs_HalMod_Init(void);

/**
 * @brief 关闭板级硬件模块
 * @return XRS_OK 成功，其他为错误码
 */
int32_t XRS_INTERNAL Xrs_HalMod_DeInit(void);

/** 按键状态：按下（对应基线 KEY_PUSH） */
#define XRS_KEY_PRESSED (0)
/** 按键状态：松开（对应基线 KEY_RELE） */
#define XRS_KEY_RELEASED (1)

/**
 * @brief 读取复位按键状态
 * @param ps32KeyState 输出：XRS_KEY_PRESSED=按下 / XRS_KEY_RELEASED=松开
 * @return XRS_OK 成功；XRS_ERR_PARAM 空指针；XRS_ERR_NOT_INIT 未初始化；XRS_ERR_IO 读取失败
 */
int32_t Xrs_HalMod_GetResetKeyStatus(int32_t *ps32KeyState);

/**
 * @brief 读取一键呼叫/挂断按键状态（兼容 GPIO 与 ADC 两种硬件）
 * @param ps32CallState   输出：呼叫键 XRS_KEY_PRESSED / XRS_KEY_RELEASED
 * @param ps32HangupState 输出：挂断键 XRS_KEY_PRESSED / XRS_KEY_RELEASED
 * @return XRS_OK 成功；XRS_ERR_PARAM 空指针；XRS_ERR_NOT_INIT 未初始化；XRS_ERR_IO 读取失败
 * @note  ADC 硬件时单路电压同时区分呼叫/挂断；GPIO 硬件时两键各占一路。
 */
int32_t Xrs_HalMod_GetCallKeyStatus(int32_t *ps32CallState, int32_t *ps32HangupState);

/**
 * @brief 设置背光亮度
 * @param level 背光亮度，0-100
 * @return XRS_OK 成功；其他为错误码
 */
int32_t Xrs_HalMod_SetBackLightLevel(int level);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_HALMOD_H__ */
