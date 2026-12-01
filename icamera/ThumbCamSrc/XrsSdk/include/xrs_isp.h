/**
 * @file xrs_isp.h
 * @brief xrssdk ISP 模块对外接口
 *
 * 职责：图像传感器参数调节（亮度 / 白平衡 / 防频闪 / 镜像）。
 */
#ifndef __XRS_ISP_H_
#define __XRS_ISP_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 设置亮度
 * @param s32Value 亮度值（0~255）
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_ISP_SetBrightness(int32_t s32Value);

/**
 * @brief 设置白平衡模式
 * @param eMode 自动 / 手动
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_ISP_SetWhiteBalance(XRS_WB_E eMode);

/**
 * @brief 设置色温
 * @param s32Value 色温值
 * @return XRS_OK 成功；XRS_ERR_UNSUPPORT 基线未开放通用运行时接口
 */
int32_t Xrs_ISP_SetColorTemperature(int32_t s32Value);

/**
 * @brief 读取当前亮度
 * @param ps32Value 输出参数，亮度值
 * @return XRS_OK 成功
 * @note  优先返回基线真实值，保证与硬件一致。
 */
int32_t XRS_ISP_GetBrightness(int32_t *ps32Value);

/**
 * @brief 设置手动白平衡色温
 * @param s32Value 色温值
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_ISP_SetColorTemperature(int32_t s32Value);

/**
 * @brief 设置防频闪模式
 * @param eMode 关闭 / 50Hz / 60Hz
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_ISP_SetAntiFlicker(XRS_ANTIFLICKER_E eMode);

/**
 * @brief 设置镜像翻转
 * @param eMode 不翻转 / 水平 / 垂直
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_ISP_SetMirror(XRS_MIRROR_E eMode);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_ISP_H_ */
