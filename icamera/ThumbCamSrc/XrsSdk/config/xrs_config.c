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

/*! ini 文件内部固定路径 */
#define XRS_CONFIG_FILE_PATH "/mnt/mtd/config/xrssdk.ini"

/*! ini 文件最大长度 */
#define XRS_CONFIG_MAX_SIZE (16 * 1024)

/*! 模块内配置实例 */
static XRS_CONFIG_S g_stConfig;

/*!
*  @brief 去除字符串首尾空白
*  @param pszStr 字符串（原地修改）
*  @return 无
*/
static void TrimStr(char *pszStr)
{
    if (NULL == pszStr)
    {
        return;
    }

    size_t len = strlen(pszStr);
    while (len > 0 && isspace((unsigned char)pszStr[len - 1]))
    {
        pszStr[--len] = '\0';
    }

    char *pHead = pszStr;
    while (*pHead != '\0' && isspace((unsigned char)*pHead))
    {
        ++pHead;
    }
    if (pHead != pszStr)
    {
        memmove(pszStr, pHead, strlen(pHead) + 1);
    }
}

/*!
*  @brief 从 ini 文件中读取指定段指定键的字符串值
*  @param pszSection 段名
*  @param pszKey     键名
*  @param pszValue   输出缓冲
*  @param s32Size    输出缓冲大小
*  @param pszDefault 默认值（可为 NULL）
*  @param pszFile    ini 文件路径
*  @return 1 读取成功，0 未找到（输出默认值）
*/
static int32_t ReadIniString(const char *pszSection, const char *pszKey, char *pszValue, int32_t s32Size,
                             const char *pszDefault, const char *pszFile)
{
    if (NULL == pszSection || NULL == pszKey || NULL == pszValue || s32Size <= 0)
    {
        return 0;
    }

    FILE *fp = fopen(pszFile, "r");
    if (NULL == fp)
    {
        if (NULL != pszDefault)
        {
            snprintf(pszValue, (size_t)s32Size, "%s", pszDefault);
        }
        else
        {
            pszValue[0] = '\0';
        }
        return 0;
    }

    char szLine[256];
    char szCurSection[64] = {0};
    char szKey[64] = {0};
    int32_t bFound = 0;

    while (NULL != fgets(szLine, (int)sizeof(szLine), fp))
    {
        /* 去掉行尾换行 */
        size_t len = strlen(szLine);
        while (len > 0 && ('\n' == szLine[len - 1] || '\r' == szLine[len - 1]))
        {
            szLine[--len] = '\0';
        }

        TrimStr(szLine);
        if ('\0' == szLine[0] || ';' == szLine[0])
        {
            continue;
        }

        /* 段头 */
        if ('[' == szLine[0])
        {
            char *pEnd = strchr(szLine, ']');
            if (NULL != pEnd)
            {
                *pEnd = '\0';
                /* 段名长度受限，超长直接跳过该段 */
                if (strlen(szLine + 1) >= sizeof(szCurSection))
                {
                    XRS_LOG_W("ini section name too long, ignored");
                    continue;
                }
                memcpy(szCurSection, szLine + 1, strlen(szLine + 1) + 1);
                TrimStr(szCurSection);
            }
            continue;
        }

        /* 键值对：只有当前段匹配才生效 */
        if (0 != strcmp(szCurSection, pszSection))
        {
            continue;
        }

        char *pEq = strchr(szLine, '=');
        if (NULL == pEq)
        {
            continue;
        }
        *pEq = '\0';
        /* 键名长度受限，超长直接跳过该行 */
        if (strlen(szLine) >= sizeof(szKey))
        {
            continue;
        }
        memcpy(szKey, szLine, strlen(szLine) + 1);
        TrimStr(szKey);

        if (0 != strcmp(szKey, pszKey))
        {
            continue;
        }

        snprintf(pszValue, (size_t)s32Size, "%s", pEq + 1);
        TrimStr(pszValue);
        bFound = 1;
        break;
    }

    fclose(fp);

    if (!bFound && NULL != pszDefault)
    {
        snprintf(pszValue, (size_t)s32Size, "%s", pszDefault);
    }
    return bFound;
}

/*!
*  @brief 从 ini 文件中读取指定段指定键的整数值
*  @param pszSection 段名
*  @param pszKey     键名
*  @param s32Default 默认值
*  @param pszFile    ini 文件路径
*  @return 读取到的整数值，未找到时返回默认值
*/
static int32_t ReadIniInt(const char *pszSection, const char *pszKey, int32_t s32Default, const char *pszFile)
{
    char szValue[64] = {0};
    if (!ReadIniString(pszSection, pszKey, szValue, (int32_t)sizeof(szValue), NULL, pszFile))
    {
        return s32Default;
    }
    return (int32_t)atoi(szValue);
}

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
    pstConfig->stVideo.u32MainBitrateKbps = 1024;
    pstConfig->stVideo.u32MainGop = 40;
    pstConfig->stVideo.s32MainCodec = XRS_VIDEO_CODEC_H265;
    /* 子码流：与 LCD 240x320 竖屏一致 */
    pstConfig->stVideo.u32SubWidth = 240;
    pstConfig->stVideo.u32SubHeight = 320;

    /* 音频：G711U */
    pstConfig->stAudio.s32Codec = XRS_AUDIO_CODEC_G711U;
    pstConfig->stAudio.u32SampleRate = 8000;
    pstConfig->stAudio.s32Volume = 50;

    /* 抓拍 */
    pstConfig->stSnapshot.u32JpegQuality = 90;

    /* OSD */
    pstConfig->stOsd.s32WatermarkEnable = 0;
    pstConfig->stOsd.s32TimeStampEnable = 1;
    snprintf(pstConfig->stOsd.szWatermark, sizeof(pstConfig->stOsd.szWatermark), "%s", "");

    return XRS_OK;
}

int32_t Xrs_Config_Load(XRS_CONFIG_S *pstConfig)
{
    if (NULL == pstConfig)
    {
        return XRS_ERR_PARAM;
    }

    /* 先填默认值，再由 ini 覆盖 */
    Xrs_Config_SetDefault(pstConfig);

    const char *pszFile = XRS_CONFIG_FILE_PATH;
    FILE *fp = fopen(pszFile, "r");
    if (NULL == fp)
    {
        XRS_LOG_W("config file %s not found, use default values", pszFile);
        memcpy(&g_stConfig, pstConfig, sizeof(XRS_CONFIG_S));
        return XRS_OK;
    }
    fclose(fp);

    /* 视频 */
    pstConfig->stVideo.u32MainWidth =
        (uint32_t)ReadIniInt("XRS_VIDEO", "MainWidth", (int32_t)pstConfig->stVideo.u32MainWidth, pszFile);
    pstConfig->stVideo.u32MainHeight =
        (uint32_t)ReadIniInt("XRS_VIDEO", "MainHeight", (int32_t)pstConfig->stVideo.u32MainHeight, pszFile);
    pstConfig->stVideo.u32MainFps =
        (uint32_t)ReadIniInt("XRS_VIDEO", "MainFps", (int32_t)pstConfig->stVideo.u32MainFps, pszFile);
    pstConfig->stVideo.u32MainBitrateKbps =
        (uint32_t)ReadIniInt("XRS_VIDEO", "MainBitrateKbps", (int32_t)pstConfig->stVideo.u32MainBitrateKbps, pszFile);
    pstConfig->stVideo.u32MainGop =
        (uint32_t)ReadIniInt("XRS_VIDEO", "MainGop", (int32_t)pstConfig->stVideo.u32MainGop, pszFile);
    pstConfig->stVideo.s32MainCodec =
        ReadIniInt("XRS_VIDEO", "MainEncodeType", pstConfig->stVideo.s32MainCodec, pszFile);
    pstConfig->stVideo.u32SubWidth =
        (uint32_t)ReadIniInt("XRS_VIDEO", "SubWidth", (int32_t)pstConfig->stVideo.u32SubWidth, pszFile);
    pstConfig->stVideo.u32SubHeight =
        (uint32_t)ReadIniInt("XRS_VIDEO", "SubHeight", (int32_t)pstConfig->stVideo.u32SubHeight, pszFile);

    /* 音频 */
    pstConfig->stAudio.s32Codec = ReadIniInt("XRS_AUDIO", "AudioType", pstConfig->stAudio.s32Codec, pszFile);
    pstConfig->stAudio.u32SampleRate =
        (uint32_t)ReadIniInt("XRS_AUDIO", "SampleRate", (int32_t)pstConfig->stAudio.u32SampleRate, pszFile);
    pstConfig->stAudio.s32Volume = ReadIniInt("XRS_AUDIO", "Volume", pstConfig->stAudio.s32Volume, pszFile);

    /* 抓拍 */
    pstConfig->stSnapshot.u32JpegQuality =
        (uint32_t)ReadIniInt("XRS_SNAPSHOT", "JpegQuality", (int32_t)pstConfig->stSnapshot.u32JpegQuality, pszFile);

    /* OSD */
    pstConfig->stOsd.s32WatermarkEnable =
        ReadIniInt("XRS_OSD", "WatermarkEnable", pstConfig->stOsd.s32WatermarkEnable, pszFile);
    pstConfig->stOsd.s32TimeStampEnable =
        ReadIniInt("XRS_OSD", "TimeStampEnable", pstConfig->stOsd.s32TimeStampEnable, pszFile);
    ReadIniString("XRS_OSD", "Watermark", pstConfig->stOsd.szWatermark, (int32_t)sizeof(pstConfig->stOsd.szWatermark),
                  pstConfig->stOsd.szWatermark, pszFile);

    memcpy(&g_stConfig, pstConfig, sizeof(XRS_CONFIG_S));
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
