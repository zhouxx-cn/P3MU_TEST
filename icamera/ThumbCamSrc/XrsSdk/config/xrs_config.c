/**
 * @file xrs_config.c
 * @brief xrssdk 配置模块实现
 *
 * 采用模块自带的极简 ini 解析器，不依赖 DVR_SDK/PUB 的 inifile.c，
 * 以保证 xrssdk 零外部链接依赖、便于后续整体裁剪。
 *
 * ini 语法约定：
 *   - [Section] 为段，段内 Key=Value 生效
 *   - ';' 开头为注释
 *   - 不支持多行值
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "xrs_config.h"
#include "xrs_log.h"
#include "xrs_video.h" /* Xrs_Video_GetGearAttr：ResGear 档位展开 */
#include "param_api.h"
#include "global_filepath.h"

/*! ini 文件最大长度 */
#define XRS_CONFIG_MAX_SIZE (16 * 1024)

/*! 模块内配置实例 */
static XRS_CONFIG_S g_stConfig;

int32_t Xrs_Config_SetDefault(XRS_CONFIG_S *pstConfig)
{
    if (NULL == pstConfig)
    {
        return XRS_ERR_PARAM;
    }

    memset(pstConfig, 0, sizeof(XRS_CONFIG_S));

    /* 视频：IPC 规格，主码流 2304x1296 @20fps */
    pstConfig->stVideo.u32MainWidth = 2304;
    pstConfig->stVideo.u32MainHeight = 1296;
    pstConfig->stVideo.u32MainFps = 20;
    pstConfig->stVideo.u32MainBitRate = 1024;
    pstConfig->stVideo.u32MainGop = 40;
    pstConfig->stVideo.s32MainCodec = XRS_VIDEO_CODEC_H265;
    /* 子码流：与 LCD 240x320 竖屏一致 */
    pstConfig->stVideo.u32SubWidth = 240;
    pstConfig->stVideo.u32SubHeight = 320;

    /* 音频：G711U */
    pstConfig->stAudio.s32Codec = XRS_AUDIO_CODEC_G711U;
    pstConfig->stAudio.u32SampleRate = 8000;
    pstConfig->stAudio.s32Volume = 90;

    /* 抓拍 */
    pstConfig->stSnapshot.u32JpegQlty = 90;

    /* OSD */
    pstConfig->stOsd.s32WatermarkEn = 0;
    pstConfig->stOsd.s32TimeStampEn = 1;
    snprintf(pstConfig->stOsd.szWatermark, sizeof(pstConfig->stOsd.szWatermark), "%s", "");

    return XRS_OK;
}

int32_t Xrs_Config_Load(XRS_CONFIG_S *pstCfg)
{
    if (NULL == pstCfg)
    {
        return XRS_ERR_PARAM;
    }

    /* 先填默认值，再由 ini 覆盖 */
    Xrs_Config_SetDefault(pstCfg);

    const char *pszFile = IDVR_CURRENT_CONFIG_FILE_PATH;
    FILE *fp = fopen(pszFile, "r");
    if (NULL == fp)
    {
        XRS_LOG_W("config file %s not found, use default values", pszFile);
        memcpy(&g_stConfig, pstCfg, sizeof(XRS_CONFIG_S));
        return XRS_OK;
    }
    fclose(fp);

    /* 视频：分辨率只存档位值（ResGear） */
    int32_t s32Gear = param_get_value_int("Video", "ResGear", 0);
    (void)Xrs_Video_GetGearAttr(s32Gear, &pstCfg->stVideo.u32MainWidth, &pstCfg->stVideo.u32MainHeight);

    pstCfg->stVideo.u32MainFps = param_get_value_int("Video", "MainFps", (int)pstCfg->stVideo.u32MainFps);
    pstCfg->stVideo.u32MainBitRate = param_get_value_int("Video", "MainBitrate", (int)pstCfg->stVideo.u32MainBitRate);

    pstCfg->stVideo.u32MainGop = param_get_value_int("Video", "MainGop", (int)pstCfg->stVideo.u32MainGop);
    pstCfg->stVideo.s32MainCodec = param_get_value_int("Video", "MainEncType", (int)pstCfg->stVideo.s32MainCodec);

    pstCfg->stVideo.u32SubWidth = param_get_value_int("Video", "SubWidth", (int)pstCfg->stVideo.u32SubWidth);
    pstCfg->stVideo.u32SubHeight = param_get_value_int("Video", "SubHeight", (int)pstCfg->stVideo.u32SubHeight);

    /* 音频：[AUDIO_IN]（mic 采集，当前唯一生效）；[AUDIO_OUT]（喇叭预留，生效链后续接） */
    pstCfg->stAudio.s32Codec = param_get_value_int("AudioIn", "AudioType", (int)pstCfg->stAudio.s32Codec);
    pstCfg->stAudio.u32SampleRate = param_get_value_int("AudioIn", "SampleRate", (int)pstCfg->stAudio.u32SampleRate);
    pstCfg->stAudio.s32Volume = param_get_value_int("AudioIn", "Volume", (int)pstCfg->stAudio.s32Volume);

    /* 抓拍 */
    pstCfg->stSnapshot.u32JpegQlty =
        param_get_value_int("SnapShot", "JpegQuality", (int)pstCfg->stSnapshot.u32JpegQlty);

    /* OSD */
    pstCfg->stOsd.s32WatermarkEn = param_get_value_int("OsdCfg", "WatermarkEnable", (int)pstCfg->stOsd.s32WatermarkEn);
    pstCfg->stOsd.s32TimeStampEn = param_get_value_int("OsdCfg", "TimeStampEnable", (int)pstCfg->stOsd.s32TimeStampEn);

    param_get_value_str("OsdCfg", "Watermark", pstCfg->stOsd.szWatermark, pstCfg->stOsd.szWatermark,
                        sizeof(pstCfg->stOsd.szWatermark));

    memcpy(&g_stConfig, pstCfg, sizeof(XRS_CONFIG_S));

    XRS_LOG_I("config loaded from %s", pszFile);
    return XRS_OK;
}

int32_t Xrs_Config_Get(XRS_CONFIG_S *pstConfig)
{
    if (NULL == pstConfig)
    {
        return XRS_ERR_PARAM;
    }

    if (0 == g_stConfig.stVideo.u32MainWidth)
    {
        /* 尚未加载过，先填默认值 */
        Xrs_Config_SetDefault(&g_stConfig);
    }

    memcpy(pstConfig, &g_stConfig, sizeof(XRS_CONFIG_S));
    return XRS_OK;
}
