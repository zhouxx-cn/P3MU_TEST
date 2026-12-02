/**
 * @file    param_api.c
 * @brief   配置模块对外门面实现（纯 C）
 *
 * 以 param.c 的全局单例（cfg_get_instance）为底座，绑定主配置 Edvr.cfg，
 * 对外提供统一读写入口。单例设为「立即落盘」模式：param_save 直接写盘。
 */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#include "LogManager.h"
#include "param_api.h"
#include "param.h"

/* 主配置文件路径：默认取自工程统一的 global_filepath.h，允许编译期覆盖 */
#include "global_filepath.h"

#ifndef PAR_CFG_FILE
#define PAR_CFG_FILE IDVR_CURRENT_CONFIG_FILE_PATH /* /mnt/mtd/config/Edvr.cfg */
#endif
#ifndef PAR_CFG_BAK_FILE
#define PAR_CFG_BAK_FILE IDVR_BACKUP_CONFIG_FILE_PATH /* /mnt/mtd/config/Edvr.cfg-bak */
#endif
#ifndef PAR_CFG_DEF_FILE
#define PAR_CFG_DEF_FILE IDVR_DEFAULT_CONFIG_FILE_PATH /* /mnt/mtd/config/Edvr.default */
#endif
#ifndef PAR_CFG_FLAG_FILE
#define PAR_CFG_FLAG_FILE IDVR_RECOVER_CONTROL_CONFIG_FILE_PATH /* /mnt/mtd/config/Edvr.flag */
#endif

/* ============================ 模块状态 ============================ */

static cfg_handle_t *g_cfg = NULL;                             /*!< 指向全局单例（绑定 Edvr.cfg） */
static int g_inited = 0;                                       /*!< 是否已初始化 */
static pthread_mutex_t g_init_mtx = PTHREAD_MUTEX_INITIALIZER; /*!< 初始化锁 */

/* ============================ 内部工具 ============================ */

/*!
 *  @brief 加载回退链：现网 Edvr.cfg → 备份 Edvr.cfg-bak → 默认 Edvr.default → 空配置
 *  @note  现网是主配置，须读写加载（cfg_load_file，缺失即创建、可写回），因此先用
 *         access 探测是否存在再加载，避免无脑创建而跳过回退；备份/默认是参考文件，
 *         用只读加载（cfg_load_file_ro：缺失即失败、禁止写回源文件，防止污染它们），
 *         命中后 cfg_save_as_file 写回现网，再以读写方式重绑现网。
 */
static int param_load_chain(void)
{
    /* 1) 现网存在 → 读写加载；有内容即用（空/损坏则继续回退） */
    if (0 == access(PAR_CFG_FILE, F_OK))
    {
        int ret = cfg_load_file(g_cfg, PAR_CFG_FILE);
        if (CFG_OK == ret)
        {
            OPEN_LOG_I("[PAR] loaded current config %s", PAR_CFG_FILE);
            return CFG_OK;
        }
        OPEN_LOG_W("[PAR] current config %s unusable(ret=%d), try recover", PAR_CFG_FILE, ret);
    }
    else
    {
        OPEN_LOG_W("[PAR] current config %s missing, try recover", PAR_CFG_FILE);
    }

    /* 2) 备份（只读参考）→ 写回现网并以读写重绑 */
    if (0 == access(PAR_CFG_BAK_FILE, F_OK) && CFG_OK == cfg_load_file_ro(g_cfg, PAR_CFG_BAK_FILE))
    {
        OPEN_LOG_W("[PAR] recover from backup %s", PAR_CFG_BAK_FILE);
        cfg_save_as_file(g_cfg, PAR_CFG_FILE);
        return cfg_load_file(g_cfg, PAR_CFG_FILE);
    }

    /* 3) 默认（只读参考）→ 写回现网并以读写重绑 */
    if (0 == access(PAR_CFG_DEF_FILE, F_OK) && CFG_OK == cfg_load_file_ro(g_cfg, PAR_CFG_DEF_FILE))
    {
        OPEN_LOG_W("[PAR] recover from default %s", PAR_CFG_DEF_FILE);
        cfg_save_as_file(g_cfg, PAR_CFG_FILE);
        return cfg_load_file(g_cfg, PAR_CFG_FILE);
    }

    /* 4) 全部不可用：创建空的现网配置并绑定（读写） */
    OPEN_LOG_E("[PAR] no usable config, create empty %s", PAR_CFG_FILE);
    int ret = cfg_load_file(g_cfg, PAR_CFG_FILE);
    return (CFG_ERR_EMPTY_FILE == ret) ? CFG_OK : ret;
}

/* ============================ 初始化 ============================ */

int param_init(void)
{
    pthread_mutex_lock(&g_init_mtx);
    if (g_inited)
    {
        pthread_mutex_unlock(&g_init_mtx);
        return CFG_OK;
    }

    g_cfg = cfg_get_instance();
    if (NULL == g_cfg)
    {
        pthread_mutex_unlock(&g_init_mtx);
        OPEN_LOG_E("[PAR] get singleton failed");
        return CFG_ERR_ALLOC;
    }

    cfg_set_save_soon(g_cfg, 1); /* param_save 立即落盘 */

    int ret = param_load_chain();
    g_inited = 1;
    pthread_mutex_unlock(&g_init_mtx);

    OPEN_LOG_I("[PAR] init done, ret=%d", ret);
    return ret;
}

int param_uninit(void)
{
    pthread_mutex_lock(&g_init_mtx);
    int ret = CFG_OK;
    if (g_inited && NULL != g_cfg)
    {
        ret = cfg_unload_file(g_cfg);
    }
    g_inited = 0;
    pthread_mutex_unlock(&g_init_mtx);
    return ret;
}

/* ============================ 读取 ============================ */

int param_get_value_int(const char *section, const char *key, int def_val)
{
    if (!g_inited)
    {
        OPEN_LOG_E("[PAR] not inited, get_int [%s]%s", section ? section : "", key ? key : "");
        return def_val;
    }
    return cfg_get_value_int(g_cfg, section, key, def_val);
}

long long param_get_value_long(const char *section, const char *key, long long def_val)
{
    if (!g_inited)
    {
        OPEN_LOG_E("[PAR] not inited, get_long [%s]%s", section ? section : "", key ? key : "");
        return def_val;
    }
    return cfg_get_value_long(g_cfg, section, key, def_val);
}

char *param_get_value_str(const char *section, const char *key, const char *def_val, char *out_buf, int out_size)
{
    if (!g_inited)
    {
        /* 未初始化时退化为返回默认值，避免调用方拿到未定义内容 */
        if (NULL == out_buf || out_size <= 0)
        {
            return NULL;
        }
        if (NULL != def_val)
        {
            snprintf(out_buf, out_size, "%s", def_val);
        }
        else
        {
            out_buf[0] = '\0';
        }
        OPEN_LOG_E("[PAR] not inited, get_str [%s]%s", section ? section : "", key ? key : "");
        return out_buf;
    }
    return cfg_get_value_str(g_cfg, section, key, def_val, out_buf, out_size);
}

/* ============================ 写入 ============================ */

int param_set_value_int(const char *section, const char *key, int value)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_set_value_int(g_cfg, section, key, value);
}

int param_set_value_long(const char *section, const char *key, long long value)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_set_value_long(g_cfg, section, key, value);
}

int param_set_value_str(const char *section, const char *key, const char *value)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_set_value_str(g_cfg, section, key, value);
}

/* ============================ 保存 ============================ */

int param_save(void)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_save_file(g_cfg); /* 单例为立即落盘模式：直接写盘并备份 */
}

int param_save_no_backup(void)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_save_file_real(g_cfg, 1);
}

/* ============================ 查询 ============================ */

int param_check_section_exist(const char *section)
{
    return g_inited ? cfg_check_section_exist(g_cfg, section) : 0;
}

int param_check_key_exist(const char *section, const char *key)
{
    return g_inited ? cfg_check_key_exist(g_cfg, section, key) : 0;
}

int param_is_changed(void)
{
    return g_inited ? cfg_is_changed(g_cfg) : 0;
}

/* ============================ 恢复默认 / 升级合并 ============================ */

int param_resume_default(const char *def_file, const char *flag_file)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_resume_def_cfg(g_cfg, def_file ? def_file : PAR_CFG_DEF_FILE, flag_file ? flag_file : PAR_CFG_FLAG_FILE);
}

int param_update(const char *new_file, const char *flag_file)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_update_cfg(g_cfg, new_file, flag_file);
}

/* ============================ 导入 / 导出 ============================ */

int param_load(const char *file)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_load_file(g_cfg, file);
}

int param_save_as(const char *file)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    return cfg_save_as_file(g_cfg, file);
}

/* ============================ 落盘开关 / 只读保护 ============================ */

int param_forbid_save(int forbid)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    cfg_forbid_save_file(g_cfg, forbid);
    return CFG_OK;
}

int param_lock_bak_file(int lock)
{
    if (!g_inited)
    {
        return CFG_ERR_NOT_LOADED;
    }
    cfg_lock_bak_file(g_cfg, lock);
    return CFG_OK;
}

int param_set_readonly_file(const char *file)
{
    return cfg_set_read_only_cfg_file(file);
}
