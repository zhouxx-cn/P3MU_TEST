/**
 * @file    param_api.h
 * @brief   配置模块对外门面（纯 C）
 *
 * 职责：对外提供唯一的配置读写入口，内部以 param.c 的全局单例为底座，
 *       绑定并维护主配置文件 Edvr.cfg。其它模块一律通过本接口读写配置，
 *       不直接触碰 cfg_* 低层接口，也不直接读写 Edvr.cfg 文件。
 *
 * 用法：
 *   1. 进程启动时调用一次 param_init()（在任何配置读写之前）；
 *   2. 之后各模块用 param_get_value_* / param_set_value_* 读写；
 *   3. 修改后调用 param_save() 落盘到 Edvr.cfg。
 *
 *
 * 返回码复用 param.h 的 CFG_*，0（CFG_OK）表示成功。
 */
#ifndef __PARAM_API_H__
#define __PARAM_API_H__

#include "param.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* ============================ 初始化 ============================ */

/**
 * @brief  初始化配置模块并加载主配置 Edvr.cfg
 * @return CFG_OK 成功，其它为错误码
 * @note   加载采用回退链：现网 Edvr.cfg → 备份 Edvr.cfg-bak → 默认 Edvr.default；
 *         任一可用即写回为现网 Edvr.cfg；全部不可用时创建空配置。
 *         重复调用安全（仅首次生效）。须在其它模块读写配置前于启动阶段调用。
 */
int param_init(void);

/**
 * @brief  逆初始化：卸载内存配置并解除绑定（一般进程退出时调用）
 * @return CFG_OK 成功，其它为错误码
 */
int param_uninit(void);

/* ============================ 读取 ============================ */

/** @brief 读整型，缺失返回 def_val */
int param_get_value_int(const char *section, const char *key, int def_val);

/** @brief 读长整型，缺失返回 def_val */
long long param_get_value_long(const char *section, const char *key, long long def_val);

/**
 * @brief  读字符串到 out_buf，缺失返回 def_val
 * @return out_buf；参数非法返回 NULL
 */
char *param_get_value_str(const char *section, const char *key, const char *def_val, char *out_buf, int out_size);

/* ============================ 写入（写内存，需 param_save 落盘）============================ */

int param_set_value_int(const char *section, const char *key, int value);
int param_set_value_long(const char *section, const char *key, long long value);
int param_set_value_str(const char *section, const char *key, const char *value);

/* ============================ 保存 ============================ */

/**
 * @brief  立即落盘到 Edvr.cfg（先把原文件备份为 Edvr.cfg-bak 再原子写入）
 * @return CFG_OK 成功，其它为错误码
 */
int param_save(void);

/** @brief 立即落盘到 Edvr.cfg，但不产生 -bak 备份 */
int param_save_no_backup(void);

/* ============================ 查询 ============================ */

int param_check_section_exist(const char *section);
int param_check_key_exist(const char *section, const char *key);
int param_is_changed(void);

/* ============================ 恢复默认 / 升级合并 ============================ */

/**
 * @brief  恢复默认配置
 * @param  def_file  默认配置文件；NULL 使用内置 Edvr.default
 * @param  flag_file 保留项标记文件（其中值为 1 的 key 保留当前值不恢复）；
 *                   NULL 使用内置 Edvr.flag，文件不存在则全部恢复默认
 * @return CFG_OK 成功，其它为错误码
 * @note   恢复前自动把当前 Edvr.cfg 备份为 Edvr.cfg-bak
 */
int param_resume_default(const char *def_file, const char *flag_file);

/**
 * @brief  升级合并：把 new_file 中的项合并进当前配置并落盘
 * @param  new_file  新配置文件
 * @param  flag_file 需覆盖项标记文件（值为 1 才覆盖）；NULL 表示全部覆盖
 * @return CFG_OK 成功，其它为错误码
 */
int param_update(const char *new_file, const char *flag_file);

/* ============================ 导入 / 导出 ============================ */

/** @brief 导入：重新绑定并加载指定配置文件（之后读写作用于该文件） */
int param_load(const char *file);

/** @brief 导出：把当前配置另存到指定文件（不改变当前绑定，不产生备份） */
int param_save_as(const char *file);

/* ============================ 落盘开关 / 只读保护 ============================ */

/** @brief 禁止/解除落盘（恢复出厂等场景防止中间态写入）：1 禁止，0 解除 */
int param_forbid_save(int forbid);

/** @brief 锁定/解除锁定落盘（锁定期间 param_save 直接跳过）：1 锁定，0 解除 */
int param_lock_bak_file(int lock);

/**
 * @brief  设置出厂只读保护文件（其中列出的 [section]key 不允许被 param_set_* 覆盖）
 * @param  file 保护配置文件；NULL 关闭保护
 * @return CFG_OK 成功，其它为错误码
 */
int param_set_readonly_file(const char *file);

#ifdef __cplusplus
}
#endif

#endif /* __PARAM_API_H__ */
