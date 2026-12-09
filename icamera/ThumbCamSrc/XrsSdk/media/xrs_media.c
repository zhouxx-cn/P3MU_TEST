/**
 * @file xrs_media.c
 * @brief xrssdk 媒体硬件通路实现（VI / VPSS / VENC）
 *
 * 全部基线媒体 API 都集中在本文件，业务模块通过本文件访问硬件。
 * 参数由调用方传入，本文件不读取配置文件、不生成默认值。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#include "xrs_media.h"
#include "visp.h"
#include "xrs_log.h"

#include "vi.h"
#include "vpss.h"
#include "venc.h"
#include "vcomm.h"
#include "msstd.h"
#include "xrs_stream.h"

/*! 芯片配置：目标ID 与 芯片个数，单芯片方案均为 0 */
static const VIDEO_CHIP_CONF_S g_stChipConf = {0, 0};

/*! VI 最大通道数（单 sensor） */
#define XRS_VI_MAX_CHN (1)

/*! VPSS 最大输入通道数（= 最大视频输入路数） */
#define XRS_VPSS_MAX_CHN (3)

/*! VENC 最大编码通道数 */
#define XRS_VENC_MAX_CHN (1)

/*! 抓拍 JPEG 输出缓冲（4MB，仅抓拍期间临时占用） */
#define XRS_SNAP_BUF_SIZE (4 * 1024 * 1024)

/*! 抓拍取帧超时（毫秒） */
#define XRS_SNAP_TIMEOUT_MS (2000)

/*! 子码流取帧超时上限（毫秒） */
#define XRS_SUB_TIMEOUT_MAX (1000)

/*! VPSS 通道默认缓存深度 */
#define XRS_VPSS_CHN_DEPTH (1)

/*! VI 实际Sensor参数 */
#define XRS_SRC_VI_FPS (30)
#define XRS_SRC_VI_WIDTH (1920)
#define XRS_SRC_VI_HEIGHT (1080)

/*! 媒体模块内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bOpened; /* VI/VPSS 通路是否已建立 */
    int32_t bViStarted;
    int32_t bVpssStarted;
    int32_t bVencStarted;
    int32_t bMainEncRunning;
    int32_t bSubChnEnabled;
    XRS_MEDIA_CONF_S stConf; /* 当前硬件参数 */
    XRS_MEDIA_ENC_S stEnc;   /* 当前编码参数 */

    /* 子码流取帧占用标记：Get/Release 必须配对 */
    int32_t bSubFrameHeld;
    VIDEO_FRM_ALG_S stSubFrm;
} XRS_MEDIA_S;

static XRS_MEDIA_S g_stMedia = {.mtx = PTHREAD_MUTEX_INITIALIZER};

/*! 抓拍串行化锁：抓拍通道是临时开关的，不允许并发 */
static pthread_mutex_t g_stSnapMtx = PTHREAD_MUTEX_INITIALIZER;

/*!
*  @brief 视频编码格式转基线负载类型
*  @param s32Codec XRS_VIDEO_CODEC_E
*  @return 基线 VPAYLOAD_TYPE_E
*/
static UINT8 CodecToPayload(int32_t s32Codec)
{
    return (UINT8)((XRS_VIDEO_CODEC_H264 == s32Codec) ? VPAYLOAD_TYPE_H264 : VPAYLOAD_TYPE_H265);
}

/*!
*  @brief 填充基线编码参数结构
*  @param pstEnc 源参数
*  @param pstOut 输出基线结构
*/
static void FillEncodeParam(const XRS_MEDIA_ENC_S *pstEnc, VENC_ENCODEPARAM_S *pstOut)
{
    memset(pstOut, 0, sizeof(*pstOut));
    pstOut->VPayloadType = CodecToPayload(pstEnc->s32Codec);
    pstOut->FrameRate = (UINT8)pstEnc->u32Fps;
    pstOut->BitRateType = (UINT8)BITRATE_TYPE_VBR;
    pstOut->width = (UINT16)pstEnc->u32Width;
    pstOut->height = (UINT16)pstEnc->u32Height;
    pstOut->BitRate = (UINT16)pstEnc->u32Kbps;
    pstOut->KeyInterval = (UINT16)pstEnc->u32Gop;
    pstOut->bOffLine = 0;
    pstOut->MaxBitRate = pstEnc->u32Kbps * 2;
    pstOut->StreamBufSize = 512 * 1024;
    pstOut->stVencQpConf.bEnbaleQp = 1;
    pstOut->stVencQpConf.u32MaxQp = 45;
    pstOut->stVencQpConf.u32MinQp = 21;
    pstOut->stVencQpConf.u32MaxIQp = 45;
    pstOut->stVencQpConf.u32MinIQp = 20;
    pstOut->stVencQpConf.u8MaxPictureQuality = 41;
    pstOut->stVencQpConf.u16MaxPictureSize = pstOut->StreamBufSize / 1024;
}

static SINT32 _Video_Get_DataFunc(SINT32 stype, SINT32 idx, SINT8 *pHead, SINT32 Headsize, char *data, SINT32 size)
{
    if (access("/mnt/mtd/testvstream", F_OK) == 0)
    {
        XRS_LOG_I("stype: %d, idx: %d, pHead: %p, Headsize: %d, data: %p, size: %d\n", stype, idx, pHead, Headsize,
                  data, size);
    }

    MSSTD_S *pstMsstd = (MSSTD_S *)pHead;
    int32_t bIsIFrame = (MSSTD_STREAM_FRAME_VIDEO_I == pstMsstd->FrameType) ? 1 : 0;
    uint32_t u32Sec = pstMsstd->TimeSec;
    uint32_t u32Usec = pstMsstd->TimeMSec * 1000;

    Xrs_Stream_PushVideo((const uint8_t *)data, size, bIsIFrame, u32Sec, u32Usec);
    return 0;
}

int32_t Xrs_Media_IsOpened(void)
{
    int32_t bOpened;
    pthread_mutex_lock(&g_stMedia.mtx);
    bOpened = g_stMedia.bOpened;
    pthread_mutex_unlock(&g_stMedia.mtx);
    return bOpened;
}

int32_t Xrs_Media_Open(const XRS_MEDIA_CONF_S *pstConf)
{
    if (NULL == pstConf)
    {
        return XRS_ERR_PARAM;
    }
    if ((0 == pstConf->u32MainWidth) || (0 == pstConf->u32MainHeight) || (0 == pstConf->u32SubWidth) ||
        (0 == pstConf->u32SubHeight))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stMedia.mtx);
    if (g_stMedia.bOpened)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_ALREADY_INIT;
    }
    g_stMedia.stConf = *pstConf;

    SINT32 s32Ret;

    /* ---------- VI ---------- */
    {
        VI_CONF_S stViConf;
        memset(&stViConf, 0, sizeof(stViConf));
        stViConf.MaxViChn = XRS_VI_MAX_CHN;
        stViConf.MaxSnsNum = XRS_VI_MAX_CHN;
        stViConf.SnsConf[0].Mode = VISP_SENSOR_MODE_RGB;
        stViConf.SnsConf[0].Type = VISP_SENSOR_GC20C3_MIPI_2M_30FPS_10BIT_2LANE;

        s32Ret = Vi_Open(XRS_VI_MAX_CHN, g_stChipConf, stViConf);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vi_Open failed(%#x)", s32Ret);
            goto err_ret;
        }

        s32Ret = Vi_Start(0, 0);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vi_Start failed(%#x)", s32Ret);
            Vi_Close(0);
            goto err_ret;
        }
        g_stMedia.bViStarted = 1;

        VI_CHN_CONF_S stViChnConf;
        memset(&stViChnConf, 0, sizeof(stViChnConf));
        stViChnConf.width = XRS_SRC_VI_WIDTH;
        stViChnConf.height = XRS_SRC_VI_HEIGHT;
        stViChnConf.MainFrame = XRS_SRC_VI_FPS;

        s32Ret = Vi_Chn_Open(0, 0, stViChnConf);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vi_Chn_Open failed(%#x)", s32Ret);
            Vi_Stop(0);
            Vi_Close(0);
            g_stMedia.bViStarted = 0;
            goto err_ret;
        }
    }

    /* ---------- VPSS ---------- */
    {
        s32Ret = Vpss_Open(XRS_VPSS_MAX_CHN, g_stChipConf);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vpss_Open failed(%#x)", s32Ret);
            goto err_vi;
        }

        VPSS_GRP_ATTR_S stGrpAttr;
        memset(&stGrpAttr, 0, sizeof(stGrpAttr));
        stGrpAttr.Width = XRS_SRC_VI_WIDTH;
        stGrpAttr.Height = XRS_SRC_VI_HEIGHT;
        stGrpAttr.EnMcf = 0;
        stGrpAttr.EnScale = 0;

        s32Ret = Vpss_Grp_Open(0, XRS_VPSS_GRP_ID, &stGrpAttr);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vpss_Grp_Open failed(%#x)", s32Ret);
            Vpss_Close(0);
            goto err_vi;
        }

        /* 主码流通道：全分辨率 */
        VPSS_CHN_ATTR_S stChnAttr;
        memset(&stChnAttr, 0, sizeof(stChnAttr));
        stChnAttr.width = (UINT16)pstConf->u32MainWidth;
        stChnAttr.height = (UINT16)pstConf->u32MainHeight;
        stChnAttr.Depth = 0;
        // stChnAttr.Depth = XRS_VPSS_CHN_DEPTH;
        s32Ret = Vpss_Chn_Open(0, XRS_VPSS_GRP_ID, XRS_VPSS_MAIN_CHN, stChnAttr);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vpss_Chn_Open main failed(%#x)", s32Ret);
            Vpss_Grp_Close(0, XRS_VPSS_GRP_ID);
            Vpss_Close(0);
            goto err_vi;
        }

        /* 子码流通道：缩放到屏幕分辨率 */
        memset(&stChnAttr, 0, sizeof(stChnAttr));
        stChnAttr.width = (UINT16)pstConf->u32SubWidth;
        stChnAttr.height = (UINT16)pstConf->u32SubHeight;
        stChnAttr.Depth = XRS_VPSS_CHN_DEPTH;
        s32Ret = Vpss_Chn_Open(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN, stChnAttr);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Vpss_Chn_Open sub failed(%#x)", s32Ret);
            Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_MAIN_CHN);
            Vpss_Grp_Close(0, XRS_VPSS_GRP_ID);
            Vpss_Close(0);
            goto err_vi;
        }

        g_stMedia.bVpssStarted = 1;
    }

    /* ---------- VENC 模块（通道按需开启，此处只打开模块） ---------- */
    {
        VENC_CONF_S stVencConf;
        memset(&stVencConf, 0, sizeof(stVencConf));

        s32Ret = Venc_Open(XRS_VENC_MAX_CHN * 3, g_stChipConf, stVencConf, NULL, NULL);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Venc_Open failed(%#x)", s32Ret);
            goto err_vpss;
        }

        s32Ret = Venc_SetChnCallback(VENC_CHNTYPE_MAIN, (VData_Callback)_Video_Get_DataFunc, NULL);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Venc_SetChnCallback failed(%#x)", s32Ret);
            goto err_vpss;
        }

        s32Ret = Venc_Start(0, 0);
        if (s32Ret < 0)
        {
            XRS_LOG_E("Venc_Start failed(%#x)", s32Ret);
            goto err_vpss;
        }

        g_stMedia.bVencStarted = 1;
    }

    g_stMedia.bOpened = 1;
    pthread_mutex_unlock(&g_stMedia.mtx);

    XRS_LOG_I("media open ok: src %ux%u@%u, main %ux%u, sub %ux%u", XRS_SRC_VI_WIDTH, XRS_SRC_VI_HEIGHT, XRS_SRC_VI_FPS,
              pstConf->u32MainWidth, pstConf->u32MainHeight, pstConf->u32SubWidth, pstConf->u32SubHeight);
    return XRS_OK;

    /* ---------- 逆序回滚 ---------- */
err_vpss:
    Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN);
    Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_MAIN_CHN);
    Vpss_Grp_Close(0, XRS_VPSS_GRP_ID);
    Vpss_Close(0);
    g_stMedia.bVpssStarted = 0;
err_vi:
    Vi_Chn_Close(0, 0);
    Vi_Stop(0);
    Vi_Close(0);
    g_stMedia.bViStarted = 0;
err_ret:
    pthread_mutex_unlock(&g_stMedia.mtx);
    XRS_LOG_E("media open failed");
    return XRS_ERR_IO;
}

int32_t Xrs_Media_Close(void)
{
    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_OK;
    }

    /* 逆序释放：编码通道 -> VENC -> VPSS -> VI */
    if (g_stMedia.bMainEncRunning)
    {
        Venc_Chn_Stop(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);
        Venc_Chn_Close(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);
        g_stMedia.bMainEncRunning = 0;
    }

    if (g_stMedia.bVencStarted)
    {
        Venc_Stop(0);
        Venc_Close(0);
        g_stMedia.bVencStarted = 0;
    }

    if (g_stMedia.bVpssStarted)
    {
        /* 先停出流再关通道，避免通道仍在出帧时被销毁 */
        if (g_stMedia.bSubChnEnabled)
        {
            Vpss_Chn_Disable(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN);
            g_stMedia.bSubChnEnabled = 0;
        }
        Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN);
        Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_MAIN_CHN);
        Vpss_Grp_Close(0, XRS_VPSS_GRP_ID);
        Vpss_Close(0);
        g_stMedia.bVpssStarted = 0;
    }

    if (g_stMedia.bViStarted)
    {
        Vi_Chn_Close(0, 0);
        Vi_Stop(0);
        Vi_Close(0);
        g_stMedia.bViStarted = 0;
    }

    g_stMedia.bSubFrameHeld = 0;
    memset(&g_stMedia.stSubFrm, 0, sizeof(g_stMedia.stSubFrm));
    g_stMedia.bOpened = 0;
    pthread_mutex_unlock(&g_stMedia.mtx);

    XRS_LOG_I("media close ok");
    return XRS_OK;
}

int32_t Xrs_Media_StartMainEncode(const XRS_MEDIA_ENC_S *pstEnc)
{
    if (NULL == pstEnc)
    {
        return XRS_ERR_PARAM;
    }
    if ((0 == pstEnc->u32Width) || (0 == pstEnc->u32Height) || (0 == pstEnc->u32Fps) || (0 == pstEnc->u32Kbps) ||
        (0 == pstEnc->u32Gop))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (g_stMedia.bMainEncRunning)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_OK;
    }

    g_stMedia.stEnc = *pstEnc;

    VENC_ENCODEPARAM_S stEncParam;
    FillEncodeParam(pstEnc, &stEncParam);

    SINT32 s32Ret = Venc_Chn_Open(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN, stEncParam, (SINT32)pstEnc->u32Fps);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Open failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_IO;
    }

    /* 绑定 VPSS 主码流通道 */
    VENC_BIND_CONF_S stBind;
    memset(&stBind, 0, sizeof(stBind));
    stBind.ChnType = (UINT8)VENC_CHNTYPE_MAIN;
    stBind.VencSrcType = VENC_SRC_TYPE_VPSS;
    stBind.VencSrcGrp = (UINT8)XRS_VPSS_GRP_ID;
    stBind.VencSrcChn = (UINT8)XRS_VPSS_MAIN_CHN;
    stBind.bOffLine = 0;
    stBind.SrcWidth = (UINT16)pstEnc->u32Width;
    stBind.SrcHeight = (UINT16)pstEnc->u32Height;

    s32Ret = Venc_Chn_Bind(0, XRS_VENC_MAIN_CHN, stBind);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Bind failed(%#x)", s32Ret);
        Venc_Chn_Close(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_IO;
    }

    s32Ret = Venc_Chn_Start(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN, 0);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Start failed(%#x)", s32Ret);
        Venc_Chn_UnBind(0, XRS_VENC_MAIN_CHN, stBind);
        Venc_Chn_Close(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_IO;
    }

    g_stMedia.bMainEncRunning = 1;
    pthread_mutex_unlock(&g_stMedia.mtx);

    XRS_LOG_I("main encode started: %ux%u@%u %ukbps gop=%u", pstEnc->u32Width, pstEnc->u32Height, pstEnc->u32Fps,
              pstEnc->u32Kbps, pstEnc->u32Gop);
    return XRS_OK;
}

int32_t Xrs_Media_StopMainEncode(void)
{
    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (!g_stMedia.bMainEncRunning)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_OK;
    }

    /* 只停编码，不清空任何上层缓冲：消费方仍需读完残留帧 */
    SINT32 s32Ret = Venc_Chn_Stop(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Stop failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_IO;
    }

    VENC_BIND_CONF_S stBind;
    memset(&stBind, 0, sizeof(stBind));
    stBind.ChnType = (UINT8)VENC_CHNTYPE_MAIN;
    stBind.VencSrcType = VENC_SRC_TYPE_VPSS;
    stBind.VencSrcGrp = (UINT8)XRS_VPSS_GRP_ID;
    stBind.VencSrcChn = (UINT8)XRS_VPSS_MAIN_CHN;
    Venc_Chn_UnBind(0, XRS_VENC_MAIN_CHN, stBind);

    Venc_Chn_Close(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN);

    g_stMedia.bMainEncRunning = 0;
    pthread_mutex_unlock(&g_stMedia.mtx);

    XRS_LOG_I("main encode stopped");
    return XRS_OK;
}

int32_t Xrs_Media_UpdateMainEncode(const XRS_MEDIA_ENC_S *pstEnc)
{
    if (NULL == pstEnc)
    {
        return XRS_ERR_PARAM;
    }
    if ((0 == pstEnc->u32Width) || (0 == pstEnc->u32Height) || (0 == pstEnc->u32Fps) || (0 == pstEnc->u32Kbps) ||
        (0 == pstEnc->u32Gop))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_NOT_INIT;
    }

    int32_t bEncChanged = (g_stMedia.stEnc.s32Codec != pstEnc->s32Codec) ||
                          (g_stMedia.stEnc.u32Width != pstEnc->u32Width) ||
                          (g_stMedia.stEnc.u32Height != pstEnc->u32Height);

    g_stMedia.stEnc = *pstEnc;

    if (!g_stMedia.bMainEncRunning)
    {
        /* 未在编码：参数已保存，下次 StartMainEncode 生效 */
        pthread_mutex_unlock(&g_stMedia.mtx);
        XRS_LOG_I("encode param stored, effective on next start");
        return XRS_OK;
    }

    SINT32 s32Ret;

    if (bEncChanged)
    {
        /* 格式/分辨率变更必须重建编码通道：先停再以新参数重开 */
        XRS_LOG_I("codec/resolution changed, rebuilding encode channel");
        pthread_mutex_unlock(&g_stMedia.mtx);

        s32Ret = Xrs_Media_StopMainEncode();
        if (XRS_OK != s32Ret)
        {
            return s32Ret;
        }
        return Xrs_Media_StartMainEncode(pstEnc);
    }

    /* 码率/GOP/帧率：热更新，无需重建通道 */
    VENC_ENCODEPARAM_S stEncParam;
    FillEncodeParam(pstEnc, &stEncParam);
    s32Ret = Venc_Chn_Set_EncodeParam(0, VENC_CHNTYPE_MAIN, XRS_VENC_MAIN_CHN, stEncParam, (SINT32)pstEnc->u32Fps);
    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Set_EncodeParam failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_IO;
    }
    pthread_mutex_unlock(&g_stMedia.mtx);

    if (s32Ret < 0)
    {
        XRS_LOG_E("Venc_Chn_Set_FrmRate failed(%#x)", s32Ret);
        return XRS_ERR_IO;
    }

    XRS_LOG_I("encode param hot-updated: %ukbps gop=%u fps=%u", pstEnc->u32Kbps, pstEnc->u32Gop, pstEnc->u32Fps);
    return XRS_OK;
}

int32_t Xrs_Media_GetSubFrame(uint8_t **ppData, uint32_t *pu32Len, uint32_t *pu32W, uint32_t *pu32H,
                              int32_t s32TimeoutMs)
{
    if ((NULL == ppData) || (NULL == pu32Len) || (NULL == pu32W) || (NULL == pu32H))
    {
        return XRS_ERR_PARAM;
    }
    if ((s32TimeoutMs < 0) || (s32TimeoutMs > XRS_SUB_TIMEOUT_MAX))
    {
        s32TimeoutMs = XRS_SUB_TIMEOUT_MAX;
    }

    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened || !g_stMedia.bVpssStarted)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_NOT_INIT;
    }
    if (g_stMedia.bSubFrameHeld)
    {
        /* 上一帧尚未释放，禁止重复取帧 */
        pthread_mutex_unlock(&g_stMedia.mtx);
        return XRS_ERR_STATE;
    }
    pthread_mutex_unlock(&g_stMedia.mtx);

    VIDEO_FRM_ALG_S stFrm;
    memset(&stFrm, 0, sizeof(stFrm));

    SINT32 s32Ret = Vpss_Chn_Get_Frm(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN, &stFrm, s32TimeoutMs);
    if (s32Ret != 0)
    {
        XRS_LOG_E("Vpss_Chn_Get_Frm failed(%#x, VpssGrp=%d, VpssChn=%d)", s32Ret, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN);
        return XRS_ERR_INTERNAL;
    }

    pthread_mutex_lock(&g_stMedia.mtx);
    g_stMedia.stSubFrm = stFrm;
    g_stMedia.bSubFrameHeld = 1;
    pthread_mutex_unlock(&g_stMedia.mtx);

    *ppData = (uint8_t *)(uintptr_t)stFrm.u64VirAddr[0];
    *pu32Len = (uint32_t)stFrm.u32FrameSize;
    *pu32W = (uint32_t)stFrm.u32Width;
    *pu32H = (uint32_t)stFrm.u32Height;
    return XRS_OK;
}

int32_t Xrs_Media_ReleaseSubFrame(void)
{
    VIDEO_FRM_ALG_S stFrm;
    int32_t bHeld = 0;

    pthread_mutex_lock(&g_stMedia.mtx);
    if (g_stMedia.bSubFrameHeld)
    {
        stFrm = g_stMedia.stSubFrm;
        g_stMedia.bSubFrameHeld = 0;
        memset(&g_stMedia.stSubFrm, 0, sizeof(g_stMedia.stSubFrm));
        bHeld = 1;
    }
    pthread_mutex_unlock(&g_stMedia.mtx);

    if (!bHeld)
    {
        return XRS_ERR_STATE;
    }

    /* 取帧与释放必须配对，否则 VPSS 通道会因缓冲耗尽而阻塞 */
    Vpss_Chn_Rel_Frm(0, XRS_VPSS_GRP_ID, XRS_VPSS_SUB_CHN, &stFrm);
    return XRS_OK;
}

int32_t Xrs_Media_CaptureJpeg(uint8_t **ppJpeg, uint32_t *pu32Len, uint32_t u32Quality)
{
    if ((NULL == ppJpeg) || (NULL == pu32Len))
    {
        return XRS_ERR_PARAM;
    }
    if ((0 == u32Quality) || (u32Quality > 100))
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stSnapMtx);

    pthread_mutex_lock(&g_stMedia.mtx);
    if (!g_stMedia.bOpened || !g_stMedia.bVpssStarted)
    {
        pthread_mutex_unlock(&g_stMedia.mtx);
        pthread_mutex_unlock(&g_stSnapMtx);
        return XRS_ERR_NOT_INIT;
    }
    uint32_t u32SnapW = g_stMedia.stConf.u32MainWidth;
    uint32_t u32SnapH = g_stMedia.stConf.u32MainHeight;
    pthread_mutex_unlock(&g_stMedia.mtx);

    /* 1. 抓拍通道按需打开：与编码通道解耦，非录像态也能拍照 */
    VPSS_CHN_ATTR_S stChnAttr;
    memset(&stChnAttr, 0, sizeof(stChnAttr));
    stChnAttr.width = (UINT16)u32SnapW;
    stChnAttr.height = (UINT16)u32SnapH;
    stChnAttr.Depth = XRS_VPSS_CHN_DEPTH;

    SINT32 s32Ret = Vpss_Chn_Open(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN, stChnAttr);
    if (s32Ret < 0)
    {
        XRS_LOG_E("snap chn open failed(%#x)", s32Ret);
        pthread_mutex_unlock(&g_stSnapMtx);
        return XRS_ERR_IO;
    }

    /* 2. 启用通道并取一帧 YUV（拉模式必须先 Enable 才会出流） */
    s32Ret = Vpss_Chn_Enable(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);
    if (s32Ret < 0)
    {
        XRS_LOG_E("snap chn enable failed(%#x)", s32Ret);
        Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);
        pthread_mutex_unlock(&g_stSnapMtx);
        return XRS_ERR_IO;
    }

    VIDEO_FRM_ALG_S stFrm;
    memset(&stFrm, 0, sizeof(stFrm));
    s32Ret = Vpss_Chn_Get_Frm(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN, &stFrm, XRS_SNAP_TIMEOUT_MS);
    if (s32Ret < 0)
    {
        XRS_LOG_E("snap get frame failed(%#x)", s32Ret);
        Vpss_Chn_Disable(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);
        Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);
        pthread_mutex_unlock(&g_stSnapMtx);
        return XRS_ERR_TIMEOUT;
    }

    /* 3. 硬编 JPEG（输出为纯 JPEG，不含 MSSTD 头） */
    uint8_t *pJpeg = (uint8_t *)malloc(XRS_SNAP_BUF_SIZE);
    int32_t s32JpegLen = 0;
    int32_t s32Result = XRS_ERR_NOMEM;

    if (NULL != pJpeg)
    {
        memset(pJpeg, 0, XRS_SNAP_BUF_SIZE);
        s32Ret = Venc_FrameEncToJpeg(0, &stFrm, pJpeg, XRS_SNAP_BUF_SIZE, &s32JpegLen, (UINT32)u32Quality);
        if ((s32Ret < 0) || (s32JpegLen <= 0))
        {
            XRS_LOG_E("Venc_FrameEncToJpeg failed(%#x, len=%d)", s32Ret, s32JpegLen);
            free(pJpeg);
            pJpeg = NULL;
            s32Result = XRS_ERR_IO;
        }
        else
        {
            s32Result = XRS_OK;
        }
    }
    else
    {
        XRS_LOG_E("snapshot malloc %d bytes failed", XRS_SNAP_BUF_SIZE);
    }

    /* 4. 释放帧并关闭临时通道（无论成功与否都要执行） */
    Vpss_Chn_Rel_Frm(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN, &stFrm);
    Vpss_Chn_Disable(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);
    Vpss_Chn_Close(0, XRS_VPSS_GRP_ID, XRS_VPSS_SNAP_CHN);

    pthread_mutex_unlock(&g_stSnapMtx);

    if (XRS_OK != s32Result)
    {
        return s32Result;
    }

    *ppJpeg = pJpeg;
    *pu32Len = (uint32_t)s32JpegLen;
    return XRS_OK;
}
