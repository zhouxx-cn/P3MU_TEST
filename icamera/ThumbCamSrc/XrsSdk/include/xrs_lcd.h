/**
 * @file xrs_lcd.h
 * @brief xrssdk LCD 模块对外接口
 *
 * 职责：LCD 送显。
 * 初始化/反初始化由 Xrs_Sdk_Init / Xrs_Sdk_DeInit 统一调度，
 * 本头文件只暴露运行时送显接口。
 */
#ifndef __XRS_LCD_H_
#define __XRS_LCD_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 送显一帧图像
 * @param pData 帧数据指针（RGB565 整帧）
 * @param u32DataSize 帧数据大小（字节）
 * @return XRS_OK 成功；XRS_ERR_PARAM 空指针/大小为 0；XRS_ERR_NOT_INIT 未初始化；XRS_ERR_IO 送显失败
 */
int32_t Xrs_Lcd_RefreshFrame(uint8_t *pData, uint32_t u32DataSize);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_LCD_H_ */
