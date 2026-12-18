/**
 * @file    filemng_ctrl.h
 * @brief   文件索引控制门面：HiXuanyuan filemng（DTCF 命名/登记/空间监测/断电修复）
 *
 * 架构定位（阶段 3）：
 *   - filemng 与 storagemng/recordmng 是三足独立的 SDK 组件：storagemng 管
 *     卡的插拔挂载，filemng 管卡上文件的 DTCF 索引与空间治理，recordmng 只
 *     埋 FILE_END 事件。本文件把三者缝合：SD 挂载事件驱动 filemng 就绪、
 *     录像结束事件驱动文件登记、上电驱动断电修复（SS_MP4_RepairFile 由
 *     filemng repairer 内部调用，业务侧零 mp4 库感知）。
 *   - 录像文件命名权收归 filemng：rec_ctrl 的 getFilenameCb 经本门面取
 *     DTCF 名（GenerateFileName），SD 未就绪时录像启动直接失败。
 *
 * 事件流（全部经自有 eventhub）：
 *   storage_ctrl --SD_INSERT/REMOVE--> 本门面工作线程（SetDiskState/Repair，
 *   耗时操作不占 hub 派发线程）
 *   recordmng --EVENTHUB_EV_RECMNG_FILE_END--> 本门面 hub 回调（AddFile 登记）
 *   filemng --EVENTHUB_EV_FILEMNG_SPACE_FULL/...--> 日志留痕（业务消费留阶段 4）
 *   SDK 事件已由 eventhub_app_init 统一注册，模块层 RegisterEvent() 仅作兼容占位
 */

#ifndef __FILEMNG_CTRL_H__
#define __FILEMNG_CTRL_H__

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief  初始化文件索引门面（注册 SDK 事件 + 订阅桥 + 启动工作线程）
 * @return 0 成功，-1 失败（重复初始化 / 订阅或线程创建失败）
 * @note   须在 storage_ctrl_init（发布 SD 事件）与 rec_ctrl_init（注册
 *         RECMNG 事件）之后调用；SD 挂载是异步事件，初始化返回时 filemng
 *         未必就绪，录像前以 filemng_ctrl_is_ready 为准
 */
int filemng_ctrl_init(void);

/**
 * @brief  反初始化文件索引门面（停工作线程 + filemng 逆使能 + Deinit）
 */
void filemng_ctrl_uninit(void);

/**
 * @brief  查询 filemng 是否就绪（可生成文件名/登记文件）
 * @return 1 就绪（Init 且 SetDiskState(TRUE) 完成），0 未就绪
 * @note   rec_ctrl getFilenameCb 前置检查用；未就绪时 recstart 返回失败
 */
int filemng_ctrl_is_ready(void);

/**
 * @brief  生成下一录像文件名（DTCF 语义，rec_ctrl getFilenameCb 唯一入口）
 * @param[out] out    输出完整路径（含挂载点，如 <mnt>/norm/xxx.MP4）
 * @param[in]  outLen 输出缓冲长度（须 >= OT_APPCOMM_MAX_FILENAME_LEN）
 * @return 0 成功，-1 失败（未就绪 / DTCF 名额耗尽 / 参数非法）
 * @note   调用即完成断电修复登记（filemng 内部写入 .LastFileName 清单）
 *         并计入"录制中"计数（spacemonitor 循环覆盖的使能条件），
 *         因此仅在任务确实要落盘时调用，失败即丢弃不留脏计数
 */
int filemng_ctrl_gen_rec_name(char *out, int outLen);

/**
 * @brief  RShell 调试：列出 DTCF 索引内的文件对象（filemng_ls 命令后端）
 * @param[in] maxLines 最大打印条数（防刷屏，0 取默认 64）
 */
void filemng_ctrl_list_files(int maxLines);

/**
 * @brief  RShell 调试：手动触发一次断电修复（filemng_repair 命令后端）
 * @return 0 成功，-1 失败（未就绪 / SDK 返回错误）
 */
int filemng_ctrl_repair_now(void);

/**
 * @brief  循环覆盖删旧文件回调（recordmng 循环策略轮换时调用，其线程上下文）
 * @param  filename 被覆盖的旧文件完整路径
 * @return 0 成功，-1 失败（参数非法 / 删除失败）
 * @note   直接移除文件并发布 FILE_LIST_CHANGED(1=删除)；DTCF 索引失配由
 *         下次上电 Repair/GetFsInfo 兜底（回调热路径不做索引级操作）。
 *         与 OT_RECMNG_DelFileCb（td_s32 (*)(const td_char *)）ABI 兼容，
 *         rec_ctrl 侧显式转换后挂入 TaskAttr
 */
int filemng_ctrl_loop_del_cb(const char *filename);

#ifdef __cplusplus
}
#endif
#endif /* __FILEMNG_CTRL_H__ */
