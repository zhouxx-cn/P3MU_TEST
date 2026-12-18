/**
 * @file    storage_ctrl.h
 * @brief   SD 卡存储控制门面：HiXuanyuan storagemng → 自有 eventhub → HSM/UI
 *
 * 架构定位：
 *   本模块是"SD 卡事件源"，把海思 SDK storagemng 组件的设备生命周期事件
 *   （统一由 eventhub_app_init 注册进自有事件总线的 0x14 域 SDK 事件）翻译为 ThumbCam
 *   业务事件（0x04 STORAGE 域），HSM/UI 只消费 EVENTHUB_EV_SD_* 语义，
 *   不感知 SDK 事件体系：
 *     - MOUNTED          → EVENTHUB_EV_SD_INSERT（卡可用）
 *     - DEV_UNPLUGED     → EVENTHUB_EV_SD_REMOVE（HSM 经 hsm_event.c 停录像）
 *     - 各类错误事件     → EVENTHUB_EV_SD_ERROR（arg1 = SDK 错误码）
 *   容量/写满事件（EVENTHUB_EV_SD_FULL）由 filemng spacemonitor 二期接入。
 *
 *   设备检测/挂载/文件系统检查由 SDK storage 组件内部完成
 *   （mw_devmonitor 线程轮询 /sys/block/mmcblk* + devfsm 状态机），
 *   本模块只做初始化编排与事件翻译，不自行轮询设备。
 */

#ifndef __STORAGE_CTRL_H__
#define __STORAGE_CTRL_H__

/* ---- 板级默认（阶段 3 起为存储域单一事实源，filemng_ctrl 直接引用）----
 * 真机首测核对：ls /dev/mmcblk* 确认分区节点；mount 确认挂载点 */
#define STORAGE_CTRL_DEV_PATH "/dev/mmcblk0p1"          /* SD 分区节点（storage 组件探测 + 挂载对象） */
#define STORAGE_CTRL_MNT_PATH "/tmp/app/disk/mmcblk0p1" /* 挂载点（录制/拍照/文件索引落盘根目录） */

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化 SD 卡存储管理（注册 SDK 事件、创建存储实例、建立事件桥）
 * @return 0 成功，-1 失败（重复初始化 / SDK 初始化失败）
 * @note   须在 eventhub_app_init() 之后、ThumCam_HSM_Start() 前后调用均可
 *         （事件桥为异步订阅，无时序强约束）
 */
int storage_ctrl_init(void);

/**
 * @brief  反初始化（销毁事件桥订阅者与存储实例）
 * @note   进程退出时调用；正常运行期不调用（拔卡由 SDK 事件自动处理）
 */
void storage_ctrl_uninit(void);

/**
 * @brief  格式化 SD 卡（走 SDK fstool 库级接口，禁止业务 shell mkfs）
 * @return 0 成功，-1 失败（未初始化 / SDK 返回非 0）
 * @note   RShell 命令 sdformat 调用入口；耗时操作，勿在状态机回调中直接调
 */
int storage_ctrl_format(void);

/**
 * @brief  RShell 调试命令：sdformat [mode]
 * @param[in] argc 参数个数（0=ADVANCED 模式，1=mode 数值）
 * @param[in] argv 参数（argv[0] 可选格式化模式：0 ADVANCED / 1 DISCARD）
 */
void shell_cmd_sdformat(int argc, char *argv[]);

#ifdef __cplusplus
}
#endif
#endif /* __STORAGE_CTRL_H__ */
