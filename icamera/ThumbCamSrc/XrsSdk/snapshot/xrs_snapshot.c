/**
 * @file xrs_snapshot.c
 * @brief xrssdk 抓拍模块实现
 *
 * 抓拍链路：临时打开 VPSS 抓拍通道 -> 取一帧 YUV -> VENC 硬编 JPEG -> 关闭通道。
 * 通路由 media 模块统一管理（与 video 共用 VPSS 组），本模块只做参数与状态管理。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "xrs_snapshot.h"
#include "xrs_config.h"
#include "xrs_media.h"
#include "xrs_log.h"

/*! 抓拍模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    uint32_t u32Quality;
} XRS_SNAPSHOT_S;

static XRS_SNAPSHOT_S g_stSnapshot = {.mtx = PTHREAD_MUTEX_INITIALIZER, .bInited = 0, .u32Quality = 90};

int32_t Xrs_Snapshot_Capture(uint8_t **ppJpeg, uint32_t *pu32Len)
{
    if (NULL == ppJpeg || NULL == pu32Len)
    {
        return XRS_ERR_PARAM;
    }
    *ppJpeg = NULL;
    *pu32Len = 0;

    pthread_mutex_lock(&g_stSnapshot.mtx);
    if (!g_stSnapshot.bInited)
    {
        pthread_mutex_unlock(&g_stSnapshot.mtx);
        return XRS_ERR_NOT_INIT;
    }
    uint32_t u32Quality = g_stSnapshot.u32Quality;
    pthread_mutex_unlock(&g_stSnapshot.mtx);

    if (!Xrs_Media_IsOpened())
    {
        XRS_LOG_E("snapshot requires media path, call video start first");
        return XRS_ERR_STATE;
    }

    return Xrs_Media_CaptureJpeg(ppJpeg, pu32Len, u32Quality);
}

int32_t Xrs_Snapshot_Release(uint8_t *pJpeg)
{
    if (NULL == pJpeg)
    {
        return XRS_ERR_PARAM;
    }

    free(pJpeg);
    return XRS_OK;
}

/*!
*  @brief 抓拍模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_Snapshot_Init(const void *pstConfig)
{
    const XRS_CONFIG_S *pstCfg = (const XRS_CONFIG_S *)pstConfig;

    pthread_mutex_lock(&g_stSnapshot.mtx);
    if (NULL != pstCfg)
    {
        g_stSnapshot.u32Quality = pstCfg->stSnapshot.u32JpegQuality;
    }
    g_stSnapshot.bInited = 1;
    pthread_mutex_unlock(&g_stSnapshot.mtx);

    return XRS_OK;
}

/*!
*  @brief 抓拍模块反初始化（由 Xrs_Sdk_DeInit 调用）
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_Snapshot_DeInit(void)
{
    pthread_mutex_lock(&g_stSnapshot.mtx);
    g_stSnapshot.bInited = 0;
    pthread_mutex_unlock(&g_stSnapshot.mtx);

    return XRS_OK;
}
