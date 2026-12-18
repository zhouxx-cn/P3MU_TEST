/**
 * @file    param_apply.h
 * @brief   参数语义层：业务参数唯一读写/生效/持久化入口
 *
 * 存储（param_api/Edvr.cfg）之上、业务之下的门面：校验→同值过滤→生效→
 * 失败回滚→成功才落盘→回执。分发表内参数禁止绕过本模块直接 param_set_value_*。
 */

#ifndef __PARAM_APPLY_H__
#define __PARAM_APPLY_H__

#include <stdint.h>
#include <stdbool.h>

#include "thumcam_hsm.h" /* HSM_MSG_PAYLOAD_MAX：与队列节点负载上限一致 */

#ifdef __cplusplus
extern "C"
{
#endif

/* 配置项 ID（分发表行键；事件 USH_CFG_UPDATE/SYS_CFG_CHANGED 的 arg1 携带） */
#define CFG_ID_RESOLUTION (0)     /* 分辨率档位：0=4K 1=2.7K 2=1080P 3=2304x1296（帧率独立配置） */
#define CFG_ID_LOOP_RECORD (1)    /* 循环录制开关 0/1 */
#define CFG_ID_AUDIO (2)          /* 录音开关 0/1 */
#define CFG_ID_WATERMARK (3)      /* 时间水印 0/1 */
#define CFG_ID_LANGUAGE (4)       /* UI 语言，与 ui_lang_id_t 对齐 */
#define CFG_ID_SAVER_TIMEOUT (5)  /* 屏保超时秒数，0 关闭 */
#define CFG_ID_AUTO_POWEROFF (6)  /* 自动关机超时秒数，0 关闭 */
#define CFG_ID_ENC_TYPE (7)       /* 编码格式：0=H264 1=H265 */
#define CFG_ID_REC_SPLIT (8)      /* 分段时长秒，0=不限（档位由 UI 限制） */
#define CFG_ID_REC_PRE_ENABLE (9) /* 预录开关 0/1 */
#define CFG_ID_REC_PRE_SEC (10)   /* 预录时长 1..10 秒 */
#define CFG_ID_AUDIO_IN (11)      /* mic 音量 0-100（当前唯一生效） */
#define CFG_ID_AUDIO_OUT (12)     /* 喇叭音量 0-100（生效链后续接入，先落盘） */
#define CFG_ID_FPS (13)           /* 帧率 fps（独立于分辨率档位） */
#define CFG_ID_MAX (14)

/** 参数值类型 */
typedef enum
{
    PARAM_VALUE_INT = 0, /* 标量（含 bool） */
    PARAM_VALUE_STR,     /* 定长字符串（随队列节点值拷贝） */
} param_value_type_e;

/** 参数值（cfg_msg_t 整体 128B 装满队列节点） */
typedef struct
{
    int type; /* param_value_type_e */
    union
    {
        int i;
        char s[HSM_MSG_PAYLOAD_MAX - 8]; /* 定长，push 侧尾部清零保证 NUL 收尾 */
    } v;
} param_value_t;

/** MSG_CFG_UPDATE 消息体（hsm_event.c 组包 → handle_cfg_update 消费） */
typedef struct
{
    int cfg_id; /* CFG_ID_* */
    param_value_t value;
} cfg_msg_t;

/* 回执生效状态（EVENTHUB_EV_SYS_CFG_CHANGED arg2） */
#define PARAM_APPLY_EFF_ACTED (0)    /* 已生效 */
#define PARAM_APPLY_EFF_PENDING (1)  /* 下次录像生效（C 类未录像） */
#define PARAM_APPLY_EFF_REJECTED (2) /* 拒绝 */

/* 错误码（param_apply_set 返回值，<0 拒绝；错误码随回执 payload 携带） */
#define PA_OK (0)          /* 已生效 */
#define PA_PENDING (1)     /* 下次录像生效 */
#define PA_ERR_PARAM (-1)  /* 未知 cfg_id / 参数非法 */
#define PA_ERR_RANGE (-2)  /* 范围/枚举校验失败 */
#define PA_ERR_BUSY (-3)   /* 录像中拒绝（C 类） */
#define PA_ERR_EFFECT (-4) /* 生效失败（内存已回滚，未落盘） */
#define PA_ERR_SAVE (-5)   /* 落盘失败（内存已回滚） */

/**
 * @brief  启动挂载：缺键补默认值 + 越界 clamp（一次 param_save 合并落盘）
 * @note   须在 param_init() 之后、XrsSdk init 之前调用（xrs_config 启动直读
 *         [XRS_VIDEO]/[XRS_AUDIO]，补键后读到的才是完整树）；分辨率按
 *         MainWidth/Height 反查档位表，旧配置在表内即兼容
 */
int param_apply_init(void);

/**
 * @brief  设置参数（HSM 线程调用）：同值过滤→范围校验→录中拒绝→写内存→
 *         生效→失败回滚→成功才 param_save
 * @return >=0 生效状态（PA_OK/PA_PENDING，即回执 arg2）；<0 PA_ERR_*
 */
int param_apply_set(int cfg_id, const param_value_t *v);

/**
 * @brief  读当前配置值（按分发表映射；任意线程可调用）
 * @return 0 成功，-1 失败（未知 cfg_id）
 */
int param_apply_get(int cfg_id, param_value_t *v);

/**
 * @brief  读当前配置整型值（便捷接口；未知 cfg_id 返回 0）
 */
int param_apply_get_int(int cfg_id);

#ifdef __cplusplus
}
#endif
#endif /* __PARAM_APPLY_H__ */
