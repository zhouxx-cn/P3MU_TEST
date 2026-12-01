/**
 * @file xrs_osd.c
 * @brief xrssdk OSD 模块实现
 *
 * 只做**编码流 OSD**（录像水印 / 时间戳），UI 叠加由 LVGL 负责。
 * 通过基线 Vosd 直接把文字叠加到主码流通道，参数立即生效。
 *
 * 约束：基线文本接口要求 Unicode（UTF-16），本模块负责 UTF-8 -> UTF-16 转换；
 *       字体点阵由基线字库管理，本模块不生成位图。
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_osd.h"
#include "xrs_config.h"
#include "xrs_log.h"

#include "vosd.h"
#include "vcomm.h"

/*! OSD 文本最大字符数（与基线 strText 容量一致） */
#define XRS_OSD_TEXT_MAX (512)

/*! OSD 水印位图 ID（同一通道下必须唯一） */
#define XRS_OSD_ID_WATERMARK (0)

/*! OSD 时间戳位图 ID */
#define XRS_OSD_ID_TIMESTAMP (1)

/*! 水印默认位置与颜色 */
#define XRS_OSD_WM_X (16)
#define XRS_OSD_WM_Y (16)
#define XRS_OSD_TS_X (16)
#define XRS_OSD_TS_Y (56)
#define XRS_OSD_COLOR_WHITE (0x00FFFFFF)

/*! OSD 模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
    int32_t bEnable;
    int32_t bTimeStampEnable;
    char szWatermark[64];
    uint32_t u32PicWidth;
    uint32_t u32PicHeight;
} XRS_OSD_S;

static XRS_OSD_S g_stOsd = {.mtx = PTHREAD_MUTEX_INITIALIZER,
                            .bInited = 0,
                            .bEnable = 0,
                            .bTimeStampEnable = 1,
                            .u32PicWidth = 2304,
                            .u32PicHeight = 1296};

/*!
*  @brief UTF-8 转 UTF-16（基线 OSD 文本要求 Unicode）
*  @param pszSrc 源字符串
*  @param pU16Dst 目标缓冲
*  @param u32DstNum 目标容量（字符数，含结尾 0）
*  @return 实际写入字符数（不含结尾 0）
*  @note  非法序列按 '?' 处理，避免死循环。
*/
static uint32_t Utf8ToUtf16(const char *pszSrc, UINT16 *pU16Dst, uint32_t u32DstNum)
{
    if ((NULL == pszSrc) || (NULL == pU16Dst) || (0 == u32DstNum))
    {
        return 0;
    }

    uint32_t u32Out = 0;
    const unsigned char *p = (const unsigned char *)pszSrc;

    while ((*p != '\0') && (u32Out < (u32DstNum - 1)))
    {
        uint32_t u32Code;
        if (*p < 0x80)
        {
            u32Code = *p++;
        }
        else if ((*p & 0xE0) == 0xC0)
        {
            if ((p[1] & 0xC0) != 0x80)
            {
                u32Code = '?';
                p++;
            }
            else
            {
                u32Code = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
                p += 2;
            }
        }
        else if ((*p & 0xF0) == 0xE0)
        {
            if (((p[1] & 0xC0) != 0x80) || ((p[2] & 0xC0) != 0x80))
            {
                u32Code = '?';
                p++;
            }
            else
            {
                u32Code = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
                p += 3;
            }
        }
        else
        {
            /* 4 字节及以上（emoji 等）：基线字库无对应字形，降级为 '?' */
            u32Code = '?';
            p++;
        }

        /* BMP 之外的码点无法用单个 UTF-16 单元表示 */
        pU16Dst[u32Out++] = (UINT16)((u32Code > 0xFFFF) ? '?' : u32Code);
    }

    pU16Dst[u32Out] = 0;
    return u32Out;
}

/*!
*  @brief 把一段文本叠加到主码流
*  @param s32Id    位图 ID
*  @param pszText  待叠加文本（UTF-8）
*  @param u32X/u32Y 左上角坐标
*  @return XRS_OK 成功，其他为错误码
*  @note  调用方需持有 g_stOsd.mtx
*/
static int32_t DrawTextLocked(int32_t s32Id, const char *pszText, uint32_t u32X, uint32_t u32Y)
{
    VOSD_TEXT_OVERYLAY_S stOverlay;
    memset(&stOverlay, 0, sizeof(stOverlay));

    stOverlay.nX = u32X;
    stOverlay.nY = u32Y;
    stOverlay.nPicWidth = g_stOsd.u32PicWidth;
    stOverlay.nPicHeight = g_stOsd.u32PicHeight;
    stOverlay.alignType = 0; /* 左对齐 */
    stOverlay.Color = XRS_OSD_COLOR_WHITE;
    stOverlay.InvEnable = 0;

    if (0 == Utf8ToUtf16(pszText, stOverlay.strText, XRS_OSD_TEXT_MAX))
    {
        /* 空文本：删除该位图，避免残留旧内容 */
        Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, s32Id);
        return XRS_OK;
    }

    SINT32 s32Ret = Vosd_Chn_SetBitMapByText(0, s32Id, VOSD_CHNTYPE_VENC_MAIN, stOverlay);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Vosd_Chn_SetBitMapByText failed(%#x), id=%d", s32Ret, s32Id);
        return XRS_ERR_IO;
    }

    return XRS_OK;
}

/*!
*  @brief 按当前开关状态重绘所有 OSD
*  @return XRS_OK 成功
*  @note  调用方需持有 g_stOsd.mtx
*/
static int32_t RedrawLocked(void)
{
    int32_t s32Ret = XRS_OK;

    /* 总开关关闭：移除全部叠加 */
    if (!g_stOsd.bEnable)
    {
        Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_WATERMARK);
        Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_TIMESTAMP);
        return XRS_OK;
    }

    /* 水印 */
    if ('\0' != g_stOsd.szWatermark[0])
    {
        s32Ret = DrawTextLocked(XRS_OSD_ID_WATERMARK, g_stOsd.szWatermark, XRS_OSD_WM_X, XRS_OSD_WM_Y);
        if (XRS_OK != s32Ret)
        {
            return s32Ret;
        }
    }
    else
    {
        Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_WATERMARK);
    }

    /* 时间戳的实时刷新由上层周期调用 Xrs_Osd_RefreshTimeStamp 驱动 */
    if (!g_stOsd.bTimeStampEnable)
    {
        Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_TIMESTAMP);
    }

    return XRS_OK;
}

int32_t Xrs_Osd_Enable(int32_t s32Enable)
{
    pthread_mutex_lock(&g_stOsd.mtx);
    if (!g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stOsd.bEnable = (0 != s32Enable) ? 1 : 0;

    /* 立即重绘，让开关真正作用到码流 */
    int32_t s32Ret = RedrawLocked();
    pthread_mutex_unlock(&g_stOsd.mtx);

    return s32Ret;
}

int32_t Xrs_Osd_SetWatermark(const char *pszText)
{
    pthread_mutex_lock(&g_stOsd.mtx);
    if (!g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_ERR_NOT_INIT;
    }

    if (NULL == pszText)
    {
        g_stOsd.szWatermark[0] = '\0';
    }
    else
    {
        snprintf(g_stOsd.szWatermark, sizeof(g_stOsd.szWatermark), "%s", pszText);
    }

    /* 立即下发到基线 */
    int32_t s32Ret = RedrawLocked();
    pthread_mutex_unlock(&g_stOsd.mtx);

    return s32Ret;
}

int32_t Xrs_Osd_SetTimeStamp(int32_t s32Enable)
{
    pthread_mutex_lock(&g_stOsd.mtx);
    if (!g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_ERR_NOT_INIT;
    }
    g_stOsd.bTimeStampEnable = (0 != s32Enable) ? 1 : 0;

    int32_t s32Ret = RedrawLocked();
    pthread_mutex_unlock(&g_stOsd.mtx);

    return s32Ret;
}

int32_t Xrs_Osd_RefreshTimeStamp(const char *pszTime)
{
    if (NULL == pszTime)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stOsd.mtx);
    if (!g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (!g_stOsd.bEnable || !g_stOsd.bTimeStampEnable)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_OK;
    }

    int32_t s32Ret = DrawTextLocked(XRS_OSD_ID_TIMESTAMP, pszTime, XRS_OSD_TS_X, XRS_OSD_TS_Y);
    pthread_mutex_unlock(&g_stOsd.mtx);

    return s32Ret;
}

int32_t Xrs_Osd_SetPictureSize(uint32_t u32Width, uint32_t u32Height)
{
    if ((0 == u32Width) || (0 == u32Height))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stOsd.mtx);
    g_stOsd.u32PicWidth = u32Width;
    g_stOsd.u32PicHeight = u32Height;

    /* 分辨率变化后 OSD 坐标基准也要跟着变 */
    int32_t s32Ret = g_stOsd.bInited ? RedrawLocked() : XRS_OK;
    pthread_mutex_unlock(&g_stOsd.mtx);

    return s32Ret;
}

/*!
*  @brief OSD 模块初始化（由 Xrs_Sdk_Init 调用）
*  @param pstConfig 配置结构体
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_Osd_Init(const void *pstConfig)
{
    const XRS_CONFIG_S *pstCfg = (const XRS_CONFIG_S *)pstConfig;

    pthread_mutex_lock(&g_stOsd.mtx);
    if (g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_OK;
    }

    if (NULL != pstCfg)
    {
        g_stOsd.bEnable = pstCfg->stOsd.s32WatermarkEnable;
        g_stOsd.bTimeStampEnable = pstCfg->stOsd.s32TimeStampEnable;
        snprintf(g_stOsd.szWatermark, sizeof(g_stOsd.szWatermark), "%s", pstCfg->stOsd.szWatermark);
    }
    g_stOsd.bInited = 1;
    pthread_mutex_unlock(&g_stOsd.mtx);

    return XRS_OK;
}

/*!
*  @brief OSD 模块反初始化（由 Xrs_Sdk_DeInit 调用）
*  @return XRS_OK 成功
*/
XRS_INTERNAL int32_t Xrs_Osd_DeInit(void)
{
    pthread_mutex_lock(&g_stOsd.mtx);
    if (!g_stOsd.bInited)
    {
        pthread_mutex_unlock(&g_stOsd.mtx);
        return XRS_OK;
    }

    /* 移除叠加，避免退出后码流仍带残影 */
    Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_WATERMARK);
    Vosd_Chn_DelBitMap(0, VOSD_CHNTYPE_VENC_MAIN, XRS_OSD_ID_TIMESTAMP);

    g_stOsd.bEnable = 0;
    g_stOsd.bInited = 0;
    pthread_mutex_unlock(&g_stOsd.mtx);

    return XRS_OK;
}
