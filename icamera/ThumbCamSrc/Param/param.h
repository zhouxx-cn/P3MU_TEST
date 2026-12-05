/**
 * @file    param.h
 * @brief   参数配置模块（纯C）
 *
 * 参考 IPC 项目的 PAR/CConfig 模块接口风格重新实现的纯 C 版本，
 * 用于 ThumbCamSrc（C 架构框架），不依赖 idvr/RNL/ATM 等老框架。
 *
 * 功能：
 *   - ini 格式配置文件的加载、解析、保存、另存、备份
 *   - 按 [Section] / Key=Value 两级结构读写参数（支持 int / long long / 字符串）
 *   - 恢复默认配置（支持 flag 文件标记不恢复项）
 *   - 配置升级合并（支持 flag 文件标记需更新项）
 *   - 只读保护配置：文件中列出的 key 不允许被 SetValue 覆盖（出厂锁定用）
 *
 * 与 PAR/CConfig 的差异：
 *   - 纯 C 句柄接口（cfg_handle_t *），无 C++ 运行时依赖
 *   - 无后台保存线程：cfg_save_file 由「立即落盘/标脏」两种模式组成，
 *     标脏模式由应用层适时调用 cfg_check_if_need_save_file 统一落盘
 *   - GetValue 对缺失项只返回默认值，不自动回写文件
 *   - 首尾校验段（[system]/dvr=idvr9000、[end]/dvr=idvr9000）与 PAR 一致强校验：
 *     加载时校验段缺失/不匹配返回 CFG_ERR_INVALID_MARK（识别掉电截断），
 *     落盘时校验段固定在文件首/尾并自动补齐
 *   - 只读保护文件路径通过 cfg_set_read_only_cfg_file 运行时设置，非编译期宏
 *
 * ini 语法约定：
 *   - [Section] 为段，段内 Key=Value 生效，段可重复出现（读取取第一个）
 *   - 整行 ';' 或 '#' 开头为注释；不支持行内注释与多行值
 *   - 长度限制：段名/键名 48 字节，键值 255 字节，单行 320 字节
 */
#ifndef __PARAM_H__
#define __PARAM_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/*! 配置句柄（不透明结构） */
typedef struct cfg_handle_t cfg_handle_t;

/*! 错误码 */
typedef enum
{
    CFG_OK = 0,             /*!< 成功 */
    CFG_ERR_PARAM,          /*!< 参数非法 */
    CFG_ERR_ALLOC,          /*!< 内存分配失败 */
    CFG_ERR_NOT_LOADED,     /*!< 句柄未绑定配置文件（保存/恢复默认等操作前置条件不满足） */
    CFG_ERR_FILE_NOT_EXIST, /*!< 文件不存在 */
    CFG_ERR_OPEN_FILE,      /*!< 文件打开失败 */
    CFG_ERR_WRITE_FILE,     /*!< 文件写入失败 */
    CFG_ERR_INVALID_FORMAT, /*!< ini 格式非法 */
    CFG_ERR_EMPTY_FILE,     /*!< 空文件（句柄已可用，内容为空） */
    CFG_ERR_READONLY,       /*!< 句柄为只读加载（cfg_load_file_ro），禁止写回源文件 */
    CFG_ERR_INVALID_MARK    /*!< 首尾校验段缺失或不匹配（[system]/dvr=idvr9000、[end]/dvr=idvr9000），文件视为不完整 */
} CFG_ERROR_E;

/*! ini 行/名称长度限制 */
#define CFG_INI_LINE_LEN (320)
#define CFG_INI_SECTION_NAME_LEN (48)
#define CFG_INI_KEY_NAME_LEN (48)
#define CFG_INI_KEY_VALUE_LEN (255)

/* ============================ 实例管理 ============================ */

/**
 * @brief  获取全局单例实例
 * @return 单例句柄（内部持有，勿调用 cfg_release_instance 释放）
 * @note   单例的保存模式为「标脏」：cfg_save_file 只标记，由
 *         cfg_check_if_need_save_file 统一落盘（应用层可在空闲时机调用）
 */
cfg_handle_t *cfg_get_instance(void);

/**
 * @brief  创建独立实例
 * @return 新实例句柄，失败返回 NULL
 * @note   独立实例的保存模式为「立即落盘」：cfg_save_file 直接写文件
 */
cfg_handle_t *cfg_new_instance(void);

/**
 * @brief  释放实例（不能用于释放 cfg_get_instance 返回的单例）
 * @param  handle 实例句柄
 */
void cfg_release_instance(cfg_handle_t *handle);

/* ============================ 文件加载/卸载 ============================ */

/**
 * @brief  加载 ini 配置文件并绑定到实例（读写方式）
 * @param  handle  实例句柄
 * @param  file_name 配置文件路径（含文件名）
 * @return CFG_OK 成功；CFG_ERR_EMPTY_FILE 文件为空（已创建并绑定，可继续使用）；
 *         CFG_ERR_INVALID_MARK 首尾校验段缺失或不匹配（内容已丢弃，不绑定）；其他为错误码
 * @note   文件不存在时会创建空文件；加载后句柄可写，可通过 cfg_save_file* 写回
 */
int cfg_load_file(cfg_handle_t *handle, const char *file_name);

/**
 * @brief  以只读方式加载 ini 配置文件并绑定到实例
 * @return CFG_OK 成功；CFG_ERR_EMPTY_FILE 文件为空；CFG_ERR_INVALID_MARK 首尾校验段
 *         缺失或不匹配；其他为错误码
 * @note   与 cfg_load_file 的两点区别：
 *         1) 文件不存在时不创建，直接返回 CFG_ERR_FILE_NOT_EXIST；
 *         2) 加载后句柄标记为只读——cfg_save_file / cfg_save_file_real 对其返回
 *            CFG_ERR_READONLY，防止误写回源文件（如 Edvr.default 等参考文件）。
 *         只读仅保护“写回绑定的源文件”，内存改值与 cfg_save_as_file 另存到其它
 *         文件仍允许。重新以 cfg_load_file 加载会恢复为可写。
 */
int cfg_load_file_ro(cfg_handle_t *handle, const char *file_name);

/**
 * @brief  释放内存中的配置数据并解除文件绑定
 * @return CFG_OK 成功，其他为错误码
 */
int cfg_unload_file(cfg_handle_t *handle);

/* ============================ 读取接口 ============================ */

/**
 * @brief  读取字符串型参数
 * @param  handle  实例句柄
 * @param  section 段名
 * @param  key     键名
 * @param  def_val 缺省值（可为 NULL，此时缺失返回空串）
 * @param  out_buf     输出缓冲
 * @param  out_size      输出缓冲大小
 * @return 返回 out_buf；参数非法时返回 NULL
 * @note   缺失项只返回默认值，不回写文件（与 PAR 自动补项行为不同）
 */
char *cfg_get_value_str(cfg_handle_t *handle, const char *section, const char *key, const char *def_val, char *out_buf,
                        int out_size);

/**
 * @brief  读取整型参数
 * @return 读取到的值，缺失时返回缺省值
 */
int cfg_get_value_int(cfg_handle_t *handle, const char *section, const char *key, int def_val);

/**
 * @brief  读取长整型参数
 * @return 读取到的值，缺失时返回缺省值
 */
long long cfg_get_value_long(cfg_handle_t *handle, const char *section, const char *key, long long def_val);

/* ============================ 写入接口 ============================ */

/**
 * @brief  设置字符串型参数（内存生效，需调用保存接口落盘）
 * @return CFG_OK 成功，其他为错误码
 * @note   若 key 在只读保护配置中，则本操作被忽略并返回 CFG_OK（同 PAR 行为）；
 *         校验段保留键 [system]/dvr、[end]/dvr 禁止改为 idvr9000 以外的值，
 *         否则返回 CFG_ERR_INVALID_MARK（校验段由落盘逻辑固定维护）
 */
int cfg_set_value_str(cfg_handle_t *handle, const char *section, const char *key, const char *value);

/**
 * @brief  设置整型参数
 * @return CFG_OK 成功，其他为错误码
 */
int cfg_set_value_int(cfg_handle_t *handle, const char *section, const char *key, int num);

/**
 * @brief  设置长整型参数
 * @return CFG_OK 成功，其他为错误码
 */
int cfg_set_value_long(cfg_handle_t *handle, const char *section, const char *key, long long num);

/* ============================ 保存接口 ============================ */

/**
 * @brief  请求保存配置到绑定的文件
 * @return CFG_OK 成功；CFG_ERR_READONLY 只读加载的句柄；其他为错误码
 * @note   立即落盘模式的实例直接写文件；标脏模式的实例只做标记，
 *         由 cfg_check_if_need_save_file 统一落盘
 */
int cfg_save_file(cfg_handle_t *handle);

/**
 * @brief  立即保存配置到绑定的文件
 * @param  handle 实例句柄
 * @param  not_need_save_bak 1=不产生 -bak 备份，0=先备份原文件再写入
 * @return CFG_OK 成功；CFG_ERR_READONLY 只读加载的句柄；其他为错误码
 * @note   落盘策略：先写 <file>.tmp 临时文件再原子 rename，成功后原文件
 *         内容保留在 <file>-bak，避免写一半断电导致配置丢失。
 *         落盘时首尾校验段（[system]/dvr=idvr9000、[end]/dvr=idvr9000）固定
 *         在文件最前/最后并自动补齐，保证写出的文件始终完整可校验
 */
int cfg_save_file_real(cfg_handle_t *handle, int not_need_save_bak);

/**
 * @brief  检查标脏数据并落盘（配合标脏模式的 cfg_save_file 使用）
 * @return CFG_OK 成功，其他为错误码
 */
int cfg_check_if_need_save_file(cfg_handle_t *handle);

/**
 * @brief  另存配置到其它文件（不改变当前绑定，不产生备份）
 * @return CFG_OK 成功，其他为错误码
 */
int cfg_save_as_file(cfg_handle_t *handle, const char *file_name);

/**
 * @brief  设置保存模式
 * @param  save_soon 1=立即落盘模式，0=标脏模式
 */
void cfg_set_save_soon(cfg_handle_t *handle, int save_soon);

/**
 * @brief  禁止/解除禁止落盘（完全恢复默认时防止中间状态写入文件）
 * @param  forbid 1=禁止落盘，0=解除
 */
void cfg_forbid_save_file(cfg_handle_t *handle, int forbid);

/**
 * @brief  锁定/解除锁定落盘（同 PAR 的 LockBakFile，锁定期间 cfg_save_file_real 直接跳过）
 * @param  lock 1=锁定，0=解除
 */
void cfg_lock_bak_file(cfg_handle_t *handle, int lock);

/* ============================ 恢复默认/升级合并 ============================ */

/**
 * @brief  恢复默认配置（要求当前实例已绑定文件）
 * @param  def_file_name 默认配置文件路径
 * @param  flag_file    标记文件路径，可为 NULL；文件中值为 1 的 key
 *                        保留当前值不恢复默认
 * @return CFG_OK 成功，其他为错误码；恢复前原文件备份为 -bak
 */
int cfg_resume_def_cfg(cfg_handle_t *handle, const char *def_file_name, const char *flag_file);

/**
 * @brief  配置升级合并（要求当前实例已绑定文件）
 * @param  new_file_name 新配置文件路径
 * @param  flag_file       标记文件路径，可为 NULL；NULL 时新文件中所有
 *                           key 均覆盖当前值，否则仅覆盖标记为 1 的 key
 * @return CFG_OK 成功，其他为错误码；合并前原文件备份为 -bak
 */
int cfg_update_cfg(cfg_handle_t *handle, const char *new_file_name, const char *flag_file);

/* ============================ 查询接口 ============================ */

/**
 * @brief  检测段名是否存在
 * @return 1 存在，0 不存在
 */
int cfg_check_section_exist(cfg_handle_t *handle, const char *section);

/**
 * @brief  检测段下的键是否存在
 * @return 1 存在，0 不存在
 */
int cfg_check_key_exist(cfg_handle_t *handle, const char *section, const char *key);

/**
 * @brief  配置数据是否有改动（未落盘）
 * @return 1 有改动，0 无改动
 */
int cfg_is_changed(cfg_handle_t *handle);

/**
 * @brief  清除改动标记（不落盘，一般配合 cfg_forbid_save_file 使用）
 */
void cfg_clear_change_flag(cfg_handle_t *handle);

/* ============================ 只读保护 ============================ */

/**
 * @brief  设置只读保护配置文件路径（全局生效，对应 PAR 的 customrocfg）
 * @param  file_name 保护配置文件路径；NULL 表示关闭只读保护
 * @return CFG_OK 成功，其他为错误码
 * @note   文件为 ini 格式，其中列出的 [Section]/Key 不允许被任何实例的
 *         SetValue 覆盖；文件在首次 SetValue 时惰性加载
 */
int cfg_set_read_only_cfg_file(const char *file_name);

/* ============================ 调试 ============================ */

/**
 * @brief  打印内存中的全部配置（调试用）
 */
void cfg_print(cfg_handle_t *handle);

#ifdef __cplusplus
}
#endif

#endif /* __PARAM_H__ */
