/**
 * @file    thumcam_hsm.h
 * @brief   拇指相机整机层次化状态机（HFSM）公共接口
 *
 * 架构分层原则（新事件架构，见 doc/UI和HSM通信架构.md）：
 *   1. 所有输入统一经 eventhub 汇聚：按键源（input_key_ctrl）发布 0x02 KEY 域、
 *      UI 消费后发布 0x08 USH 意图域、硬件检测发布 0x04/0x07 等域；
 *   2. hsm_event.c（本模块内）是 eventhub → HSM 的唯一桥：把意图/硬件事件
 *      翻译为 MSG_* 经 ThumCam_HSM_PostEvent() 入队，状态机单点裁决；
 *   3. 状态机反向只发布事件：状态切换发布 EVENTHUB_EV_SYS_STATE_CHANGED、
 *      模式变化发布 SYS_MODE_CHANGED（内部 hsm_set_work_mode）、
 *      配置变化发布 SYS_CFG_CHANGED、拒绝意图发布 SYS_OP_REJECTED，
 *      UI 订阅回执刷新界面；
 *   4. 状态机不直接调用 UI 和媒体驱动。硬件/媒体动作在 Enter/Exit 回调里
 *      只写占位注释（TODO(业务层)），由上层业务实现。
 *
 * 线程模型：
 *   - 多个生产者线程调用 ThumCam_HSM_PostEvent()（内部互斥锁保护）；
 *   - 唯一的 HFSM 派发线程从消息队列取事件，单线程调用 hsm_dispatch()，
 *     保证 hsm 引擎的 current/last 状态无并发竞争；
 *   - ThumCam_HSM_GetStateName() / ThumCam_HSM_IsInState() 可在任意线程调用，
 *     读取的是派发线程发布的快照。
 */

#ifndef __THUMCAM_HSM_H__
#define __THUMCAM_HSM_H__

#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <pthread.h>

#include "hsm.h"
#include "LogManager.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HSM_ERR(format...) LOG_E(LOG_MODULE_HSM, format)
#define HSM_WARN(format...) LOG_W(LOG_MODULE_HSM, format)
#define HSM_INFO(format...) LOG_I(LOG_MODULE_HSM, format)
#define HSM_DBG(format...) LOG_D(LOG_MODULE_HSM, format)

/* ==================================================================================
 * 消息 ID 定义（用户自定义信号，必须大于 HSM_DEF_SIG）
 *
 * 事件流（见 doc/UI和HSM通信架构.md，新架构）：
 *   按键/触摸 → input_key_ctrl/SystemCtrl → eventhub(0x02 KEY 域)
 *     → UI 订阅（焦点导航/弹窗拦截）→ 消费后发布 eventhub(0x08 USH 意图域)
 *     → hsm_event.c 桥接翻译为 MSG_* → 本状态机裁决；
 *   状态机裁决结果经 notify_state_change / hsm_set_work_mode（内部，见 hsm_internal.h）反向发布
 *   eventhub(0x01 SYS 域)，UI 订阅回执刷新界面。
 * ================================================================================== */
typedef enum
{
    /* ---- 用户意图（hsm_event.c 从 eventhub USH 域翻译；与 UI-HSM-事件全量清单对齐） ---- */
    MSG_MODE_SELECT = HSM_DEF_SIG + 1, /* 切换工作模式（param = thumcam_work_mode_e 值） */
    MSG_PAGE_BACK,                     /* 页面返回（param = 恢复的拍摄模式 thumcam_work_mode_e 值） */
    MSG_REC_START,                     /* 开始录像（子模式由工作模式决定，param 保留兼容、忽略） */
    MSG_REC_STOP,                      /* 停止录像 */
    MSG_PHOTO_SNAP,                    /* 拍照单拍 */
    MSG_PHOTO_DELAY,                   /* 倒计时拍照（param = 秒，0 表示用已配置值） */
    MSG_PHOTO_DELAY_CANCEL,            /* 取消倒计时拍照 */
    MSG_PB_PREV,                       /* 回放上一个文件 */
    MSG_PB_NEXT,                       /* 回放下一个文件 */
    MSG_PB_DELETE,                     /* 回放删除文件（param = 文件序号） */
    MSG_USB_MODE_SELECT,               /* USB 模式选择（param = thumcam_usb_mode_e 值） */
    MSG_CFG_UPDATE,                    /* 配置更新（param = cfg_msg_t 值拷贝，见 SystemCtrl/param_apply.h） */
    MSG_WIFI_SWITCH,                   /* WiFi 开关（param = int 值拷贝 0/1；不走配置，即时生效） */
    MSG_FORMAT_SD,                     /* 格式化 SD 卡（慢任务线程执行，完成发 SYS_FORMAT_DONE） */
    MSG_FACTORY_RESET,                 /* 恢复出厂（慢任务线程执行，完成发 SYS_FACTORY_DONE） */
    MSG_USER_ACTIVITY,                 /* 用户活动：重置计时器；屏保/休眠态作为唤醒源 */

    /* ---- 原始电源键（input_key_ctrl → eventhub KEY 域 → hsm_event.c；
     *      电源键无 UI 上下文（关机/开机），不经过 UI 翻译） ---- */
    MSG_KEY_POWER_SHORT, /* 电源键短按（释放时确认）：开机 / WORKING 态亮熄屏切换 */
    MSG_KEY_POWER_LONG,  /* 电源键长按：关机 */

    /* ---- 系统定时器（HFSM 内部定时器产生，见 ThumCam_HSM_SetTimeouts） ---- */
    MSG_SAVER_TIMEOUT,    /* 屏保超时：置 screen_off 信号熄屏（WORKING 统一处理，业务不中断） */
    MSG_SLEEP_TIMEOUT,    /* 休眠超时：非工作状态进休眠（停组待机/拍照模式页/设置页
                             → SYS_SLEEP）；工作状态拒绝（上浮 WORKING 丢弃） */
    MSG_AUTO_POWEROFF,    /* 自动关机超时 */
    MSG_DELAY_PHOTO_TICK, /* 倒计时拍照 tick（仅 PHOTO_DELAY 态收到） */

    /* ---- 硬件/外设（hsm_event.c 从 eventhub SYS/STORAGE/DEVICE 域翻译） ---- */
    MSG_USB_INSERT, /* USB 插入 */
    MSG_USB_REMOVE, /* USB 拔出 */
    MSG_SD_REMOVE,  /* SD 卡拔出 */
    MSG_BAT_LOW,    /* 低电量告警 */
    MSG_OVER_TEMP,  /* 过热保护 */

    /* ---- 业务完成（hsm_event.c 从 eventhub MEDIA 域翻译） ---- */
    MSG_PHOTO_DONE,        /* 抓拍完成（param 无） */
    MSG_REC_SEGMENT_DONE,  /* 分段录像：当前段写完 */
    MSG_PRODUCT_TEST_EXIT, /* 产测退出指令 */
} thumcam_msg_e;

/* 工作模式（与 eventhub_events.h 的 EVENTHUB_WORK_MODE_*、
 * UI 的 ui_work_mode_t 数值严格对齐，三方不得单独调整） */
typedef enum
{
    THUMCAM_MODE_RECORD = 0, /* 录像模式（默认） */
    THUMCAM_MODE_PHOTO,      /* 拍照模式 */
    THUMCAM_MODE_TIMELAPSE,  /* 延时摄影模式 */
    THUMCAM_MODE_SLOW,       /* 慢动作模式 */
    THUMCAM_MODE_PLAYBACK,   /* 回放模式 */
    THUMCAM_MODE_SETTING,    /* 设置模式 */
    THUMCAM_MODE_MAX,
} thumcam_work_mode_e;

/* 录像子模式（录像叶子 ENTER 代发 MEDIA_REC_START 的 arg1；与 EVENTHUB_REC_MODE_* 对齐） */
typedef enum
{
    THUMCAM_REC_SUB_NORMAL = 0, /* 普通录像 */
    THUMCAM_REC_SUB_TIMELAPSE,  /* 延时缩时录像 */
    THUMCAM_REC_SUB_SLOW,       /* 慢动作录像 */
} thumcam_rec_submode_e;

/* USB 工作模式（MSG_USB_MODE_SELECT 的 param 使用） */
typedef enum
{
    THUMCAM_USB_CHG_ONLY = 0, /* 仅充电：相机业务可用，禁止录像拍照 */
    THUMCAM_USB_UVC,          /* UVC 摄像头 */
    THUMCAM_USB_MASS_STORAGE, /* U 盘大容量存储 */
} thumcam_usb_mode_e;

/* ==================================================================================
 * 状态对象声明（实现在 hsm_states_*.c，层级见同目录 README.md）
 * ================================================================================== */
extern const hsm_t top_state; /* hsm 框架内置根状态，勿修改 */

/* SYS_ROOT 直接子状态 */
extern hsm_t power_off_state;    /* 关机 */
extern hsm_t product_test_state; /* 产测模式（当前仅状态壳） */
extern hsm_t working_state;      /* 整机工作超级父状态 */

/* SYS_WORKING 子状态 */
extern hsm_t sys_sleep_state;         /* 休眠（关 ISP/VENC/音频；屏保是信号不是状态，见 hsm_internal.h） */
extern hsm_t rec_group_state;         /* 录像父状态 */
extern hsm_t photo_group_state;       /* 拍照父状态 */
extern hsm_t playback_state;          /* 文件回放 */
extern hsm_t setting_menu_state;      /* 设置菜单 */
extern hsm_t usb_group_state;         /* USB 插入父状态 */

/* REC_GROUP 子状态 */
extern hsm_t rec_normal_state;      /* 普通录像（预录+分段+循环） */
extern hsm_t rec_timelapse_state;   /* 延时缩时录像 */
extern hsm_t rec_slow_motion_state; /* 慢动作录像 */

/* PHOTO_GROUP 子状态 */
extern hsm_t photo_single_state; /* 普通单拍 */
extern hsm_t photo_delay_state;  /* 倒计时定时拍照 */

/* USB_GROUP 子状态（互斥三选一） */
extern hsm_t usb_chg_only_state;     /* 仅充电 */
extern hsm_t usb_uvc_state;          /* UVC */
extern hsm_t usb_mass_storage_state; /* U 盘 */

/* ==================================================================================
 * 公共 API
 * ================================================================================== */

/* 状态切换通知回调：状态机每次跳转后调用（在派发线程上下文执行，
 * 回调里不要做重活/直接刷 GUI，GUI 框架一般要求在自己的线程刷新，
 * 建议回调里只 post 一个 LVGL 刷新任务）。
 * @from/@to 为状态名字符串（来自 hsm_t.name）。 */
typedef void (*thumcam_state_change_cb)(const char *from, const char *to);

/**
 * @brief  启动状态机（创建派发线程 + 初始化状态机到初始状态）
 * @return 0 成功，-1 失败（重复启动/线程创建失败）
 */
int ThumCam_HSM_Start(void);

/**
 * @brief  停止状态机（退出派发线程；不会主动执行当前状态的 EXIT 收尾，
 *         关机收尾应由业务通过事件驱动完成后再调用本接口）
 */
void ThumCam_HSM_Stop(void);

/* 消息负载上限（字节）：队列节点值拷贝存储；cfg_msg_t（128B）恰好装满，
 * 字符串/多字段参数一律走定长结构体值拷贝，禁止传裸指针 */
#define HSM_MSG_PAYLOAD_MAX 128

/**
 * @brief  投递事件到 HSM 队列（任意线程可调用，内部互斥）
 * @param  sig      事件信号（thumcam_msg_e）
 * @param  payload  消息体（值拷贝入队，调用返回后即可释放）；无负载传 NULL
 * @param  len      负载字节数，0 表示无负载（len > HSM_MSG_PAYLOAD_MAX 拒绝）
 * @return 0 成功；-1 失败（未启动/队列满/len 超限/参数非法，均已打日志）
 * @note   e->param 仅在状态函数本次派发期间有效，禁止保存指针；
 *         要留存必须当场拷贝（值拷贝语义，修复原 (cfg_id<<16)|value 16 位截断）
 */
int ThumCam_HSM_PostEvent(int sig, const void *payload, uint16_t len);

/**
 * @brief  用户活动通知（重置屏保/休眠/自动关机计时器）。
 *         按键/触摸/远程指令类事件在投递时会自动调用；GUI 若有其他
 *         "算作用户操作"的行为（如滑动动画持续），可显式调用本接口。
 */
void ThumCam_HSM_NotifyActivity(void);

/**
 * @brief  配置系统定时器超时时间（毫秒），0 表示禁用对应定时器
 * @param  saver_ms   屏保超时（默认 30s）
 * @param  sleep_ms   休眠超时（默认 60s，非工作状态超时进休眠）
 * @param  autooff_ms 自动关机超时（默认 0 禁用）
 */
void ThumCam_HSM_SetTimeouts(int saver_ms, int sleep_ms, int autooff_ms);

/**
 * @brief  读取系统定时器当前超时配置（毫秒，0 = 禁用）
 * @note   MSG_CFG_UPDATE 更新 SAVER_TIMEOUT / AUTO_POWEROFF 后其余项保持原值时使用
 */
void ThumCam_HSM_GetTimeouts(int *saver_ms, int *sleep_ms, int *autooff_ms);

/**
 * @brief  设置倒计时拍照秒数（PHOTO_DELAY 态进入时读取），默认 3 秒
 */
void ThumCam_HSM_SetDelayPhotoSeconds(int seconds);

/**
 * @brief  获取倒计时拍照秒数（线程安全）
 */
int ThumCam_HSM_GetDelayPhotoSeconds(void);

/**
 * @brief  注册状态切换通知回调（GUI 刷新入口）；传 NULL 注销
 */
void ThumCam_HSM_RegisterStateChangeCb(thumcam_state_change_cb cb);

/**
 * @brief  读取配置项当前值（线程安全；配置由 MSG_CFG_UPDATE 驱动，
 *         cfg_id 见 SystemCtrl/param_apply.h 的 CFG_ID_*）
 * @return 配置值；cfg_id 越界返回 0
 */
int ThumCam_HSM_GetConfig(int cfg_id);

/**
 * @brief  获取当前状态名（线程安全，读快照；未启动返回 "none"）
 */
const char *ThumCam_HSM_GetStateName(void);

/**
 * @brief  判断当前是否处于某状态或其子状态（线程安全）
 * @note   基于 hsm_is_child 的严格父子判断，state 本身相等也算 true
 * @example ThumCam_HSM_IsInState(&rec_group_state) —— 判断"是否正在录像家族"
 */
bool ThumCam_HSM_IsInState(const hsm_t *state);

/**
 * @brief  判断当前是否处于屏保息屏中（线程安全，读原子标志）
 * @note   屏保是"信号"不是状态：息屏期间业务状态不退出、录像不中断，
 *         唤醒（任意用户活动）只点亮屏幕。UI 判断"屏幕是否点亮"用本接口，
 *         判断"当前业务状态"用 ThumCam_HSM_GetStateName() / IsInState()
 */
bool ThumCam_HSM_IsScreenOff(void);

/** @brief 诊断信息打印回调（格式串 + va_list，由调用方格式化输出；
 *         RShell 的 hsminfo 命令用 OPEN 通道转发到控制台） */
typedef void (*thumcam_info_print_cb)(const char *fmt, va_list ap);

/**
 * @brief  输出状态机诊断信息：运行状态/当前状态与屏保信号/工作模式/
 *         系统定时器/配置表/消息队列水位（RShell `hsminfo` 命令入口）
 * @param  print 打印回调；传 NULL 时经模块日志（LOG_MODULE_HSM）输出
 * @note   线程安全：全部经锁保护字段与状态快照读取，可在任意线程调用
 */
void ThumCam_HSM_DumpInfo(thumcam_info_print_cb print);

#ifdef __cplusplus
}
#endif
#endif /* __THUMCAM_HSM_H__ */
