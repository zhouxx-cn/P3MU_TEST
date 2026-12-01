/**
 * @file xrs_snapshot.h
 * @brief xrssdk 抓拍模块对外接口
 *
 * 职责：触发时从 ISP/VPSS 取 YUV 并编码为 JPEG。
 */
#ifndef __XRS_SNAPSHOT_H_
#define __XRS_SNAPSHOT_H_

#include "xrs_type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 抓拍一张 JPEG
 *
 * @param ppJpeg   输出参数，JPEG 数据指针（由本模块分配）
 * @param pu32Len  输出参数，JPEG 数据长度（字节）
 * @return XRS_OK 成功，其他为错误码
 * @note  成功后必须调用 Xrs_Snapshot_Release 释放 ppJpeg，否则内存泄漏。
 */
int32_t Xrs_Snapshot_Capture(uint8_t **ppJpeg, uint32_t *pu32Len);

/**
 * @brief 释放抓拍返回的 JPEG 数据
 * @param pJpeg Xrs_Snapshot_Capture 返回的指针
 * @return XRS_OK 成功，其他为错误码
 */
int32_t Xrs_Snapshot_Release(uint8_t *pJpeg);

#ifdef __cplusplus
}
#endif

#endif /* __XRS_SNAPSHOT_H_ */
