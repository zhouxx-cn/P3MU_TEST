/**
 * @file xrs_halmod.c
 * @brief xrssdk 板级硬件模块实现
 *
 * 只封装基线的板级硬件接口（HalMod_*），不涉及任何视频通路。
 * 机型未配置某外设时，基线会返回错误，本模块统一转成 XRS_ERR_UNSUPPORT，
 * 让上层可以「有就用、没有就跳过」，而不是把机型差异泄漏到业务层。
 */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

#include "xrs_halmod.h"
#include "xrs_log.h"

#include "halmod.h"
#include "halmod_types.h"

/*! 基线错误码：模块未初始化（重复 Open 时返回，视作成功） */
#define XRS_HALMOD_ERR_REINIT (0x803C0002)

/*! 一键呼叫 ADC 阈值(单位 0.1V)：<=7 判为呼叫键按下，<=25 判为挂断键按下 */
#define XRS_KEYCALL_ADC_CALL_MAX (7)
#define XRS_KEYCALL_ADC_HANGUP_MAX (25)

/*! KeyCall 子键索引：GPIO 模式下 0=呼叫键一路、1=挂断键一路 */
#define XRS_KEYCALL_IDX_CALL (0)
#define XRS_KEYCALL_IDX_HANGUP (1)

/*! halmod 内部状态 */
typedef struct
{
    pthread_mutex_t mtx;
    int32_t bInited;
} XRS_HALMOD_S;

static XRS_HALMOD_S g_stHal = {.mtx = PTHREAD_MUTEX_INITIALIZER, .bInited = 0};

int32_t Xrs_HalMod_Init(void)
{
    pthread_mutex_lock(&g_stHal.mtx);
    if (g_stHal.bInited)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_OK;
    }

    SINT32 s32Ret = HalMod_Open(NULL);
    if (s32Ret < 0)
    {
        /* 已初始化：直接视为可用，避免上层重复 init 失败 */
        if (XRS_HALMOD_ERR_REINIT == (uint32_t)s32Ret)
        {
            g_stHal.bInited = 1;
            pthread_mutex_unlock(&g_stHal.mtx);
            XRS_LOG_I("halmod already inited by baseline");
            return XRS_OK;
        }

        /* 机型无板级外设：不阻塞启动，后续硬件接口返回 UNSUPPORT */
        XRS_LOG_W("HalMod_Open failed(%#x), board peripherals disabled", s32Ret);
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_OK;
    }

    s32Ret = HalMod_Start(0, 0);
    if (s32Ret < 0)
    {
        XRS_LOG_W("HalMod_Start failed(%#x), board peripherals disabled", s32Ret);
        HalMod_Close(0);
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_OK;
    }

    g_stHal.bInited = 1;
    pthread_mutex_unlock(&g_stHal.mtx);

    XRS_LOG_I("halmod init ok");
    return XRS_OK;
}

int32_t Xrs_HalMod_DeInit(void)
{
    pthread_mutex_lock(&g_stHal.mtx);
    if (!g_stHal.bInited)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_OK;
    }

    HalMod_Close(0);
    g_stHal.bInited = 0;
    pthread_mutex_unlock(&g_stHal.mtx);

    XRS_LOG_I("halmod deinit ok");
    return XRS_OK;
}

int32_t Xrs_HalMod_GetResetKeyStatus(int32_t *ps32KeyState)
{
    if (NULL == ps32KeyState)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stHal.mtx);
    if (!g_stHal.bInited)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_NOT_INIT;
    }

    HALMOD_DEF_KEY_ATTR_S stDefKey;
    memset(&stDefKey, 0, sizeof(stDefKey));
    SINT32 s32Ret = HalMod_Get_DefKeyAttr(0, &stDefKey);
    pthread_mutex_unlock(&g_stHal.mtx);

    if (s32Ret < 0)
    {
        return XRS_ERR_IO;
    }

    /* 与基线一致：Stat 非 0 视为按下 */
    *ps32KeyState = (0 != stDefKey.Stat) ? XRS_KEY_PRESSED : XRS_KEY_RELEASED;
    return XRS_OK;
}

int32_t Xrs_HalMod_GetCallKeyStatus(int32_t *ps32CallState, int32_t *ps32HangupState)
{
    if (NULL == ps32CallState || NULL == ps32HangupState)
    {
        return XRS_ERR_PARAM;
    }

    pthread_mutex_lock(&g_stHal.mtx);
    if (!g_stHal.bInited)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_NOT_INIT;
    }

    HALMOD_KEYCALL_ATTR_S stCall;
    memset(&stCall, 0, sizeof(stCall));
    SINT32 s32Ret = HalMod_Get_KeyCallAttr(XRS_KEYCALL_IDX_CALL, &stCall);
    if (s32Ret < 0)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_IO;
    }

    if (stCall.Type)
    {
        /* ADC 方式：单路电压值同时区分呼叫/挂断 */
        if (stCall.Stat <= XRS_KEYCALL_ADC_CALL_MAX)
        {
            *ps32CallState = XRS_KEY_PRESSED;
            *ps32HangupState = XRS_KEY_RELEASED;
        }
        else if (stCall.Stat <= XRS_KEYCALL_ADC_HANGUP_MAX)
        {
            *ps32CallState = XRS_KEY_RELEASED;
            *ps32HangupState = XRS_KEY_PRESSED;
        }
        else
        {
            *ps32CallState = XRS_KEY_RELEASED;
            *ps32HangupState = XRS_KEY_RELEASED;
        }
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_OK;
    }

    /* GPIO 方式：呼叫键取值 0/1（0 为按下） */
    *ps32CallState = (0 == stCall.Stat) ? XRS_KEY_PRESSED : XRS_KEY_RELEASED;

    /* 挂断键为另一路 GPIO */
    memset(&stCall, 0, sizeof(stCall));
    s32Ret = HalMod_Get_KeyCallAttr(XRS_KEYCALL_IDX_HANGUP, &stCall);
    if (s32Ret < 0)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_IO;
    }
    *ps32HangupState = (0 == stCall.Stat) ? XRS_KEY_PRESSED : XRS_KEY_RELEASED;

    pthread_mutex_unlock(&g_stHal.mtx);
    return XRS_OK;
}

int32_t Xrs_HalMod_SetBackLightLevel(int level)
{
    int s32Ret = 0;
    HALMOD_LIGHT_ATTR_S LightAttr = {0};

    pthread_mutex_lock(&g_stHal.mtx);
    if (!g_stHal.bInited)
    {
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_NOT_INIT;
    }

    LightAttr.Type = LIGHT_TYPE_BACK;
    LightAttr.Action = level ? HALMOD_LIGHT_ACTION_ON : HALMOD_LIGHT_ACTION_OFF;
    LightAttr.Data = level;
    LightAttr.FrqKHZ = 20;

    s32Ret = HalMod_Set_LightAttr(0, LightAttr);
    if (s32Ret < 0)
    {
        XRS_LOG_E("HalMod_Set_LightAttr failed!\n");
        pthread_mutex_unlock(&g_stHal.mtx);
        return XRS_ERR_INTERNAL;
    }

    pthread_mutex_unlock(&g_stHal.mtx);
    return XRS_OK;
}