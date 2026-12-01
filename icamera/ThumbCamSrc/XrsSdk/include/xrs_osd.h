/**
 * @file xrs_osd.h
 * @brief xrssdk OSD 模块对外接口
 *
 * 职责：仅做**编码流 OSD**（录像水印 / 时间戳）。
 * UI 叠加由 LVGL 负责，不在本模块范围内。
 */
#ifndef __XRS_OSD_H_
#define __XRS_OSD_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 使能/关闭编码流 OSD
 * @param s32Enable 1 使能，0 关闭
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Osd_Enable(int32_t s32Enable);

/**
 * @brief 设置录像水印文字
 * @param pszText 水印内容
 * @return XRS_OK 成功，其他为错误码
 * @note  传入 NULL 清除水印。
 */
int32_t Xrs_Osd_SetWatermark(const char *pszText);

/**
 * @brief 使能/关闭编码流时间戳
 * @param s32Enable 1 使能，0 关闭
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Osd_SetTimeStamp(int32_t s32Enable);

/**
 * @brief 刷新时间戳文字（由上层定时调用，如每秒一次）
 *
 * @param pszTime 时间文本（UTF-8），如 "2026-11-27 10:30:00"
 * @return XRS_OK 成功；XRS_ERR_UNSUPPORT 基线 OSD 不可用
 * @note  仅在 OSD 总开关与时间戳开关都打开时才会真正叠加。
 */
int32_t Xrs_Osd_RefreshTimeStamp(const char *pszTime);

/**
 * @brief 设置编码画面尺寸（影响 OSD 坐标基准）
 * @param u32Width  码流宽
 * @param u32Height 码流高
 * @return XRS_OK 成功，其他为错误码
 * @note  分辨率变化后应调用一次，否则 OSD 位置会偏。
 */
int32_t Xrs_Osd_SetPictureSize(uint32_t u32Width, uint32_t u32Height);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_OSD_H_ */
