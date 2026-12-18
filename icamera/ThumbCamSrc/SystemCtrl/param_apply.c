/**
 * @file    param_apply.c
 * @brief   参数语义层实现：分发表驱动（校验/生效/回滚/落盘/回执）
 *
 * 固定顺序（对齐海思轩辕 SDK statemng）：同值过滤 → 范围校验 → 录中拒绝 →
 * 写内存 → 生效（A/C）→ 失败回滚 → 成功才 param_save → 回执。
 * 生效等级：A 热改即时；C 预览态重建编码通道 + 文件层 recstart 懒生效；
 * B 预留。资源：分发表常量，无动态内存、无线程。
 */

#include <string.h>

#include "param_apply.h"
#include "param_api.h"
#include "eventhub.h"
#include "thumcam_hsm.h"
#include "rec_ctrl.h"
#include "xrs_video.h"
#include "xrs_stream.h"
#include "xrs_audio.h"
#include "LogManager.h"

#define PA_LOG_E(format...) LOG_E(LOG_MODULE_SYS, format)
#define PA_LOG_W(format...) LOG_W(LOG_MODULE_SYS, format)
#define PA_LOG_I(format...) LOG_I(LOG_MODULE_SYS, format)

#define PA_EFFECT_A (0) /* 热改即时 */
#define PA_EFFECT_B (1) /* 预留 */
#define PA_EFFECT_C (2) /* 重建生效：预览层即时 + 文件层 recstart */

typedef struct
{
    int cfg_id;
    const char *section; /* Edvr.cfg 段；NULL=不持久化（运行时开关） */
    const char *key;     /* NULL section 时无效 */
    int vmin, vmax;
    int dflt;
    int effect;
    bool reject_in_rec;  /* 录像中拒绝（C 类编码/任务参数） */
    int (*apply)(int v); /* 生效函数，NULL=仅落盘（懒生效/纯存储） */
} param_item_t;

/* ---- A 类生效 ---- */

static int pa_apply_volume(int v)
{
    int ret = (int)Xrs_Audio_SetVolume(v);
    if (ret != 0)
    {
        PA_LOG_E("Xrs_Audio_SetVolume(%d) failed: %d", v, ret);
        return -1;
    }
    return 0;
}

static int pa_apply_audio_switch(int v)
{
    return pa_apply_volume(v ? param_get_value_int("AUDIO_IN", "Volume", 90) : 0);
}

static int pa_apply_saver_timeout(int v)
{
    int saver_ms, sleep_ms, autooff_ms;

    ThumCam_HSM_GetTimeouts(&saver_ms, &sleep_ms, &autooff_ms);
    ThumCam_HSM_SetTimeouts(v * 1000, sleep_ms, autooff_ms);
    return 0;
}

static int pa_apply_auto_poweroff(int v)
{
    int saver_ms, sleep_ms, autooff_ms;

    ThumCam_HSM_GetTimeouts(&saver_ms, &sleep_ms, &autooff_ms);
    ThumCam_HSM_SetTimeouts(saver_ms, sleep_ms, v * 1000);
    return 0;
}

/* ---- C 类生效（预览层即时重建，文件层 recstart 懒生效） ---- */

static int pa_apply_resolution(int v)
{
    int ret = (int)Xrs_Video_SetResolutionGear(v);
    if (ret != 0)
    {
        PA_LOG_E("apply resolution gear %d failed: %d", v, ret);
        return -1;
    }
    return 0;
}

static int pa_apply_fps(int v)
{
    int ret = (int)Xrs_Video_SetFrameRate((uint32_t)v);
    if (ret != 0)
    {
        PA_LOG_E("Xrs_Video_SetFrameRate(%d) failed: %d", v, ret);
        return -1;
    }
    return 0;
}

static int pa_apply_enc_type(int v)
{
    XRS_VIDEO_CODEC_E codec = (v == 0) ? XRS_VIDEO_CODEC_H264 : XRS_VIDEO_CODEC_H265;
    int ret = (int)Xrs_Video_SetEncodeCodec(codec);
    if (ret != 0)
    {
        PA_LOG_E("Xrs_Video_SetEncodeCodec(%d) failed: %d", v, ret);
        return -1;
    }
    ret = (int)Xrs_Stream_SetVideoCodec((int32_t)codec);
    if (ret != 0)
    {
        PA_LOG_E("Xrs_Stream_SetVideoCodec(%d) failed: %d", (int)codec, ret);
        return -1;
    }
    return 0;
}

/* 分发表（分辨率只存档位 ResGear，W/H/Fps 映射在 XrsSdk） */
static const param_item_t s_table[] = {
    /*  cfg_id                 section    key                vmin vmax dflt eff  rec_rej  apply                */
    {CFG_ID_RESOLUTION, "VIDEO", "ResGear", 0, XRS_VIDEO_GEAR_MAX, 0, PA_EFFECT_C, true, pa_apply_resolution},
    {CFG_ID_ENC_TYPE, "VIDEO", "MainEncType", 0, 1, 1, PA_EFFECT_C, true, pa_apply_enc_type},
    {CFG_ID_LOOP_RECORD, "RECORD", "LoopRecEnable", 0, 1, 0, PA_EFFECT_C, true, NULL},
    {CFG_ID_REC_SPLIT, "RECORD", "SplitTimeSec", 0, 300, 0, PA_EFFECT_C, true, NULL},
    {CFG_ID_REC_PRE_ENABLE, "RECORD", "PreRecEnable", 0, 1, 0, PA_EFFECT_C, true, NULL},
    {CFG_ID_REC_PRE_SEC, "RECORD", "PreRecTimeSec", 1, 10, 5, PA_EFFECT_C, true, NULL},
    {CFG_ID_AUDIO, "AUDIO_IN", "Enable", 0, 1, 1, PA_EFFECT_A, false, pa_apply_audio_switch},
    {CFG_ID_AUDIO_IN, "AUDIO_IN", "Volume", 0, 100, 90, PA_EFFECT_A, false, pa_apply_volume}, /* mic */
    {CFG_ID_AUDIO_OUT, "AUDIO_OUT", "Volume", 0, 100, 90, PA_EFFECT_A, false, NULL},          /* 喇叭，生效链后续接 */
    {CFG_ID_FPS, "VIDEO", "MainFps", 1, 120, 30, PA_EFFECT_C, true, pa_apply_fps},
    {CFG_ID_SAVER_TIMEOUT, "SYSTEM", "SaverTimeoutSec", 0, 1800, 60, PA_EFFECT_A, false, pa_apply_saver_timeout},
    {CFG_ID_AUTO_POWEROFF, "SYSTEM", "AutoPoweroffSec", 0, 3600, 0, PA_EFFECT_A, false, pa_apply_auto_poweroff},
    {CFG_ID_LANGUAGE, "SYSTEM", "Language", 0, 15, 0, PA_EFFECT_A, false, NULL},
    {CFG_ID_WATERMARK, "OSD", "WatermarkEnable", 0, 1, 1, PA_EFFECT_A, false, NULL},
};
#define PA_TABLE_NUM (sizeof(s_table) / sizeof(s_table[0]))

static const param_item_t *pa_find_item(int cfg_id)
{
    unsigned i;

    for (i = 0; i < PA_TABLE_NUM; i++)
    {
        if (s_table[i].cfg_id == cfg_id)
        {
            return &s_table[i];
        }
    }
    return NULL;
}

static bool pa_check_range(const param_item_t *item, int v)
{
    return (v >= item->vmin) && (v <= item->vmax);
}

static int pa_read_value(const param_item_t *item)
{
    return param_get_value_int(item->section, item->key, item->dflt);
}

int param_apply_set(int cfg_id, const param_value_t *v)
{
    const param_item_t *item;
    int old_v, new_v, ret;

    if (v == NULL || v->type != PARAM_VALUE_INT)
    {
        PA_LOG_W("set cfg %d: bad value (type=%d)", cfg_id, (v != NULL) ? v->type : -1);
        return PA_ERR_PARAM;
    }
    item = pa_find_item(cfg_id);
    if (item == NULL)
    {
        PA_LOG_W("set cfg %d: unknown cfg_id", cfg_id);
        return PA_ERR_PARAM;
    }

    new_v = v->v.i;
    if (!pa_check_range(item, new_v))
    {
        PA_LOG_W("set cfg %d: value %d out of range [%d,%d]", cfg_id, new_v, item->vmin, item->vmax);
        return PA_ERR_RANGE;
    }

    old_v = pa_read_value(item);
    if (old_v == new_v)
    {
        return PA_OK; /* 同值过滤：不落盘，防 flash 磨损 */
    }

    if (item->reject_in_rec && rec_ctrl_is_recording())
    {
        PA_LOG_W("set cfg %d rejected: recording in progress", cfg_id);
        return PA_ERR_BUSY;
    }

    if (item->section != NULL)
    {
        ret = param_set_value_int(item->section, item->key, new_v);
        if (ret != 0)
        {
            PA_LOG_E("set cfg %d: param_set failed: %d", cfg_id, ret);
            return PA_ERR_PARAM;
        }
    }

    if (item->apply != NULL && item->apply(new_v) != 0)
    {
        if (item->section != NULL)
        {
            (void)param_set_value_int(item->section, item->key, old_v);
        }
        (void)item->apply(old_v); /* 尽力恢复硬件到旧值 */
        PA_LOG_E("set cfg %d: apply failed, rollback to %d", cfg_id, old_v);
        return PA_ERR_EFFECT;
    }

    if (item->section != NULL)
    {
        ret = param_save();
        if (ret != 0)
        {
            (void)param_set_value_int(item->section, item->key, old_v);
            if (item->apply != NULL)
            {
                (void)item->apply(old_v);
            }
            PA_LOG_E("set cfg %d: param_save failed: %d, rollback", cfg_id, ret);
            return PA_ERR_SAVE;
        }
    }

    PA_LOG_I("cfg %d(%s.%s) = %d %s", cfg_id, item->section ? item->section : "runtime", item->key ? item->key : "-",
             new_v, (item->effect == PA_EFFECT_C) ? "[pending recstart]" : "[acted]");
    return (item->effect == PA_EFFECT_C) ? PA_PENDING : PA_OK;
}

int param_apply_get(int cfg_id, param_value_t *v)
{
    const param_item_t *item;

    if (v == NULL)
    {
        return -1;
    }
    item = pa_find_item(cfg_id);
    if (item == NULL)
    {
        return -1;
    }
    v->type = PARAM_VALUE_INT;
    v->v.i = pa_read_value(item);
    return 0;
}

int param_apply_get_int(int cfg_id)
{
    param_value_t v;

    if (param_apply_get(cfg_id, &v) != 0)
    {
        return 0;
    }
    return v.v.i;
}

int param_apply_init(void)
{
    unsigned i;
    int changed = 0;

    for (i = 0; i < PA_TABLE_NUM; i++)
    {
        const param_item_t *item = &s_table[i];
        int v;

        if (item->section == NULL)
        {
            continue; /* 运行时项（WiFi 开关）不落配置 */
        }
        if (!param_check_key_exist(item->section, item->key))
        {
            (void)param_set_value_int(item->section, item->key, item->dflt);
            changed = 1;
            PA_LOG_I("cfg init: %s.%s missing, set default %d", item->section, item->key, item->dflt);
            continue;
        }
        v = pa_read_value(item);
        if (!pa_check_range(item, v))
        {
            (void)param_set_value_int(item->section, item->key, item->dflt);
            changed = 1;
            PA_LOG_W("cfg init: %s.%s=%d out of range, clamp to %d", item->section, item->key, v, item->dflt);
        }
    }

    if (changed)
    {
        int ret = param_save();
        if (ret != 0)
        {
            PA_LOG_E("param_apply_init: save failed: %d", ret);
            return -1;
        }
    }
    PA_LOG_I("param_apply_init ok (%u items)", (unsigned)PA_TABLE_NUM);
    return 0;
}
