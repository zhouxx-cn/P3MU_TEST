/**
    * @file    param.c
    * @brief   参数配置模块实现（纯C）
    *
    * 内存模型：cfg_handle_t 下挂段数组，每段下挂键值对数组，
    * 全部字符串独立 strdup，释放时统一遍历 free。
    *
    * 线程模型：每个句柄一把非递归互斥锁，公开接口加锁、内部函数
    * （cfg_ 前缀，含 cfg_trim/cfg_find_* 等）约定在持锁状态下调用，
    * 内部函数间不得再调用公开接口。
    *
    * 只读保护：g_ro_file 指向的保护配置在首次 cfg_set_value_* 时惰性
    * 加载到 g_ro_cfg，之后所有实例的写入对其中已存在的 [Section]/Key
    * 直接忽略（返回 CFG_OK），用于出厂参数锁定。
    *
    * 首尾校验段：加载时强校验 [system]/dvr=idvr9000（首）与 [end]/dvr=idvr9000
    * （尾），缺失/不匹配返回 CFG_ERR_INVALID_MARK（识别掉电截断）；落盘时两
    * 个校验段固定在文件最前/最后并自动补齐，新增段不会破坏尾标记。
    */
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "LogManager.h"
#include "param.h"

/*! 临时文件后缀 */
#define CFG_TMP_SUFFIX ".tmp"
/*! 备份文件后缀 */
#define CFG_BAK_SUFFIX "-bak"
/*! 备份 rename 重试次数 */
#define CFG_RENAME_RETRY (20)
/*! 路径缓冲大小 */
#define CFG_PATH_LEN (512)
/*! 行缓冲大小（预留换行与结束符） */
#define CFG_LINE_BUF (CFG_INI_LINE_LEN + 2)

/*! 首尾校验段：首部 [system]/dvr=idvr9000、尾部 [end]/dvr=idvr9000
 *  （对齐 PAR/Edvr.cfg 约定，checkConfigFile.sh 的 cfgComplete 据此判定文件完整性） */
#define CFG_MARK_HEAD_SECT "system"
#define CFG_MARK_TAIL_SECT "end"
#define CFG_MARK_KEY "dvr"
#define CFG_MARK_VALUE "idvr9000"

/* ============================ 数据结构 ============================ */

typedef struct
{
    char *name;  /*!< 键名 */
    char *value; /*!< 键值 */
} cfg_key_t;

typedef struct
{
    char *name;      /*!< 段名 */
    cfg_key_t *kv;   /*!< 键值数组 */
    int key_count;   /*!< 键个数 */
    int key_alloced; /*!< 键数组已分配个数 */
} cfg_section_t;

struct cfg_handle_t
{
    char *file;          /*!< 绑定的配置文件路径 */
    cfg_section_t *sect; /*!< 段数组 */
    int sect_count;      /*!< 段个数 */
    int sect_alloced;    /*!< 段数组已分配个数 */
    int dirty;           /*!< 数据已改动未落盘 */
    int need_save;       /*!< 标脏模式下的落盘请求标记 */
    int save_soon;       /*!< 1=SaveFile 立即落盘，0=标脏 */
    int forbid_save;     /*!< 1=禁止落盘 */
    int bak_lock;        /*!< 1=锁定落盘（同 PAR m_uninitStartFlag） */
    int read_only;       /*!< 1=只读加载（cfg_load_file_ro），禁止写回绑定的源文件 */
    pthread_mutex_t mtx; /*!< 句柄锁 */
};

/*! 段/键数组首次分配与递增个数 */
#define CFG_DEF_SECT_NUM (15)
#define CFG_ADD_SECT_NUM (5)
#define CFG_DEF_KEY_NUM (5)
#define CFG_ADD_KEY_NUM (5)

/* ============================ 基础工具 ============================ */

/*!
*  @brief 去除字符串首尾空白（原地修改）
*/
static void cfg_trim(char *str)
{
    if (NULL == str)
    {
        return;
    }

    size_t len = strlen(str);
    while (len > 0 && (' ' == str[len - 1] || '\t' == str[len - 1]))
    {
        str[--len] = '\0';
    }

    char *head = str;
    while (' ' == *head || '\t' == *head)
    {
        ++head;
    }
    if (head != str)
    {
        memmove(str, head, strlen(head) + 1);
    }
}

/*!
*  @brief 备份文件：path → path-bak（失败重试，原文件不存在时静默成功）
*/
static int cfg_backup_file(const char *path)
{
    char bak[CFG_PATH_LEN] = {0};
    snprintf(bak, sizeof(bak), "%s" CFG_BAK_SUFFIX, path);

    int retry = 0;
    while (0 != rename(path, bak) && retry++ < CFG_RENAME_RETRY)
    {
        usleep(1000);
    }
    return CFG_OK;
}

/*!
*  @brief 写段内键值对（持锁调用）
*  @param skip_key 跳过该键名（写 NULL 不跳过）；用于校验段保留键由固定标记行输出
*  @return CFG_OK 成功，CFG_ERR_WRITE_FILE 写失败
*/
static int cfg_write_section_keys(FILE *fp, const cfg_section_t *sect, const char *skip_key)
{
    for (int j = 0; j < sect->key_count; j++)
    {
        if (NULL != skip_key && 0 == strcmp(sect->kv[j].name, skip_key))
        {
            continue;
        }
        if (fprintf(fp, "%s=%s\n", sect->kv[j].name, sect->kv[j].value) < 0)
        {
            return CFG_ERR_WRITE_FILE;
        }
    }
    return CFG_OK;
}

/*!
*  @brief 原子写文件：写 path.tmp 后 rename 覆盖 path
*  @note  首尾校验段固定输出：[system]/dvr=idvr9000 在文件最前、[end]/dvr=idvr9000
*         在文件最后，内存中缺失时自动补齐。普通段新增后不会排到 [end] 之后，
*         保证 checkConfigFile.sh 的 cfgComplete 与下次加载强校验均能通过
*/
static int cfg_write_file_atomically(const char *path, const cfg_handle_t *handle)
{
    char tmp[CFG_PATH_LEN] = {0};
    snprintf(tmp, sizeof(tmp), "%s" CFG_TMP_SUFFIX, path);

    FILE *fp = fopen(tmp, "w");
    if (NULL == fp)
    {
        LOG_E(LOG_MODULE_PUB, "[CFG] open %s failed", tmp);
        return CFG_ERR_OPEN_FILE;
    }

    /* 首部校验段：固定标记行 + [system] 段其余键 */
    if (fprintf(fp, "\n[%s]\n%s=%s\n", CFG_MARK_HEAD_SECT, CFG_MARK_KEY, CFG_MARK_VALUE) < 0)
    {
        goto write_err;
    }
    for (int i = 0; i < handle->sect_count; i++)
    {
        const cfg_section_t *sect = &handle->sect[i];
        if (0 == strcmp(sect->name, CFG_MARK_HEAD_SECT) && CFG_OK != cfg_write_section_keys(fp, sect, CFG_MARK_KEY))
        {
            goto write_err;
        }
    }

    /* 普通段（校验段除外，防止排到尾标记之后） */
    for (int i = 0; i < handle->sect_count; i++)
    {
        const cfg_section_t *sect = &handle->sect[i];
        if (0 == strcmp(sect->name, CFG_MARK_HEAD_SECT) || 0 == strcmp(sect->name, CFG_MARK_TAIL_SECT))
        {
            continue;
        }
        if (fprintf(fp, "\n[%s]\n", sect->name) < 0)
        {
            goto write_err;
        }
        if (CFG_OK != cfg_write_section_keys(fp, sect, NULL))
        {
            goto write_err;
        }
    }

    /* 尾部校验段：固定标记行 + [end] 段其余键 */
    if (fprintf(fp, "\n[%s]\n%s=%s\n", CFG_MARK_TAIL_SECT, CFG_MARK_KEY, CFG_MARK_VALUE) < 0)
    {
        goto write_err;
    }
    for (int i = 0; i < handle->sect_count; i++)
    {
        const cfg_section_t *sect = &handle->sect[i];
        if (0 == strcmp(sect->name, CFG_MARK_TAIL_SECT) && CFG_OK != cfg_write_section_keys(fp, sect, CFG_MARK_KEY))
        {
            goto write_err;
        }
    }

    if (0 != fflush(fp) || 0 != fsync(fileno(fp)))
    {
        goto write_err;
    }
    fclose(fp);

    int renamed = 0;
    for (int retry = 0; retry < CFG_RENAME_RETRY; retry++)
    {
        if (0 == rename(tmp, path))
        {
            renamed = 1;
            break;
        }
        usleep(1000);
    }
    if (!renamed)
    {
        LOG_E(LOG_MODULE_PUB, "[CFG] rename %s -> %s failed: %s", tmp, path, strerror(errno));
        unlink(tmp);
        return CFG_ERR_WRITE_FILE;
    }
    return CFG_OK;

write_err:
    LOG_E(LOG_MODULE_PUB, "[CFG] write %s failed: %s", tmp, strerror(errno));
    fclose(fp);
    unlink(tmp);
    return CFG_ERR_WRITE_FILE;
}

/* ============================ 查找/增删 ============================ */

/*! 查找段（持锁调用），找不到返回 NULL */
static cfg_section_t *cfg_find_section(const cfg_handle_t *handle, const char *section)
{
    for (int i = 0; i < handle->sect_count; i++)
    {
        if (0 == strcmp(handle->sect[i].name, section))
        {
            return &handle->sect[i];
        }
    }
    return NULL;
}

/*! 查找键（持锁调用），找不到返回 NULL */
static cfg_key_t *cfg_find_key(const cfg_section_t *sect, const char *key)
{
    for (int i = 0; i < sect->key_count; i++)
    {
        if (0 == strcmp(sect->kv[i].name, key))
        {
            return &sect->kv[i];
        }
    }
    return NULL;
}

/*! 添加空段（持锁调用），失败返回 NULL */
static cfg_section_t *cfg_add_section(cfg_handle_t *handle, const char *name)
{
    if (handle->sect_count >= handle->sect_alloced)
    {
        int new_alloc = (0 == handle->sect_alloced) ? CFG_DEF_SECT_NUM : handle->sect_alloced + CFG_ADD_SECT_NUM;
        cfg_section_t *new_cfg = (cfg_section_t *)realloc(handle->sect, sizeof(cfg_section_t) * new_alloc);
        if (NULL == new_cfg)
        {
            return NULL;
        }
        handle->sect = new_cfg;
        handle->sect_alloced = new_alloc;
    }

    cfg_section_t *sect = &handle->sect[handle->sect_count];
    memset(sect, 0, sizeof(cfg_section_t));
    sect->name = strdup(name);
    if (NULL == sect->name)
    {
        return NULL;
    }
    handle->sect_count++;
    return sect;
}

/*! 向段添加键值（持锁调用），成功返回 CFG_OK */
static int cfg_add_key(cfg_section_t *sect, const char *name, const char *value)
{
    if (sect->key_count >= sect->key_alloced)
    {
        int new_alloc = (0 == sect->key_alloced) ? CFG_DEF_KEY_NUM : sect->key_alloced + CFG_ADD_KEY_NUM;
        cfg_key_t *new_cfg = (cfg_key_t *)realloc(sect->kv, sizeof(cfg_key_t) * new_alloc);
        if (NULL == new_cfg)
        {
            return CFG_ERR_ALLOC;
        }
        sect->kv = new_cfg;
        sect->key_alloced = new_alloc;
    }

    cfg_key_t *kv = &sect->kv[sect->key_count];
    kv->name = strdup(name);
    kv->value = strdup(value);
    if (NULL == kv->name || NULL == kv->value)
    {
        free(kv->name);
        free(kv->value);
        kv->name = NULL;
        kv->value = NULL;
        return CFG_ERR_ALLOC;
    }
    sect->key_count++;
    return CFG_OK;
}

/*! 释放全部段内存（持锁调用） */
static void cfg_free_memory(cfg_handle_t *handle)
{
    for (int i = 0; i < handle->sect_count; i++)
    {
        cfg_section_t *sect = &handle->sect[i];
        for (int j = 0; j < sect->key_count; j++)
        {
            free(sect->kv[j].name);
            free(sect->kv[j].value);
        }
        free(sect->kv);
        free(sect->name);
    }
    free(handle->sect);
    handle->sect = NULL;
    handle->sect_count = 0;
    handle->sect_alloced = 0;
}

/* ============================ 只读保护配置 ============================ */

/*! 只读保护文件路径（NULL 表示未启用） */
static char *g_ro_file = NULL;
/*! 只读保护配置句柄（惰性加载） */
static cfg_handle_t *g_ro_cfg = NULL;
/*! 只读保护加载状态：-1 未尝试，其他为 cfg_load_file_ro 返回值 */
static int g_ro_status = -1;
/*! 只读保护惰性加载锁（锁序：句柄锁 → g_mtx_ro → ro 句柄锁） */
static pthread_mutex_t g_mtx_ro = PTHREAD_MUTEX_INITIALIZER;

int cfg_set_read_only_cfg_file(const char *file_name)
{
    pthread_mutex_lock(&g_mtx_ro);
    free(g_ro_file);
    g_ro_file = (NULL != file_name) ? strdup(file_name) : NULL;
    /* 路径变化后重新加载 */
    if (NULL != g_ro_cfg)
    {
        cfg_release_instance(g_ro_cfg);
        g_ro_cfg = NULL;
    }
    g_ro_status = -1;
    pthread_mutex_unlock(&g_mtx_ro);
    return CFG_OK;
}

/*! 确保只读保护配置已加载（g_mtx_ro 持锁调用，仅尝试一次） */
static void cfg_ensure_ro_loaded(void)
{
    if (NULL == g_ro_file || NULL != g_ro_cfg)
    {
        return;
    }
    g_ro_cfg = cfg_new_instance();
    if (NULL == g_ro_cfg)
    {
        return;
    }
    g_ro_status = cfg_load_file_ro(g_ro_cfg, g_ro_file);
    if (CFG_OK != g_ro_status)
    {
        LOG_W(LOG_MODULE_PUB, "[CFG] load readonly cfg %s ret=%d, protection disabled", g_ro_file, g_ro_status);
    }
}

/*! 只读保护检查：key 受保护返回 1（可在外部句柄持锁状态下调用） */
static int cfg_is_key_read_only(const char *section, const char *key)
{
    pthread_mutex_lock(&g_mtx_ro);
    cfg_ensure_ro_loaded();
    int read_only = (NULL != g_ro_cfg && CFG_OK == g_ro_status && cfg_check_key_exist(g_ro_cfg, section, key));
    pthread_mutex_unlock(&g_mtx_ro);
    return read_only;
}

/* ============================ ini 解析 ============================ */

/*!
*  @brief 解析段头行 "[name]"（已去空白/注释的行）
*  @return CFG_OK 成功（name 输出段名），CFG_ERR_INVALID_FORMAT 格式非法
*/
static int cfg_parse_section_name(const char *line, char *name, int name_size)
{
    const char *p = line + 1; /* 跳过 '[' */
    const char *end = strchr(p, ']');
    if (NULL == end)
    {
        return CFG_ERR_INVALID_FORMAT;
    }

    /* ']' 之后只允许空白或行内注释 */
    for (const char *q = end + 1; '\0' != *q; q++)
    {
        if (' ' != *q && '\t' != *q)
        {
            return CFG_ERR_INVALID_FORMAT;
        }
    }

    int len = (int)(end - p);
    /* 允许 ']' 紧贴段名，段名内部与结尾空白已在整行 trim 中去除 */
    if (len <= 0 || len >= name_size)
    {
        return CFG_ERR_INVALID_FORMAT;
    }
    memcpy(name, p, len);
    name[len] = '\0';
    cfg_trim(name);
    if ('\0' == name[0])
    {
        return CFG_ERR_INVALID_FORMAT;
    }
    return CFG_OK;
}

/*!
*  @brief 解析键值行 "key=value"
*  @return CFG_OK 成功，CFG_ERR_INVALID_FORMAT 格式非法
*/
static int cfg_parse_key(char *line, char *key, int key_size, char *value, int value_size)
{
    char *eq = strchr(line, '=');
    if (NULL == eq || eq == line)
    {
        return CFG_ERR_INVALID_FORMAT;
    }
    *eq = '\0';

    cfg_trim(line);
    size_t key_len = strlen(line);
    if (0 == key_len || key_len >= (size_t)key_size)
    {
        return CFG_ERR_INVALID_FORMAT;
    }
    memcpy(key, line, key_len + 1);

    cfg_trim(eq + 1);
    size_t val_len = strlen(eq + 1);
    if (val_len >= (size_t)value_size)
    {
        LOG_E(LOG_MODULE_PUB, "[CFG] value too long, key=%s, max=%d", key, value_size - 1);
        return CFG_ERR_INVALID_FORMAT;
    }
    memcpy(value, eq + 1, val_len + 1);
    return CFG_OK;
}

/*!
*  @brief 校验首尾校验段（持锁调用）：首个段须为 [system] 且含 dvr=idvr9000，
*         最后一个段须为 [end] 且含 dvr=idvr9000
*  @note  校验段是掉电完整性的唯一标记：写盘先写内容后写尾标记，截断的文件
*         必然缺尾标记，据此拒绝加载坏文件（同 PAR 强校验语义）
*  @return CFG_OK 校验通过，CFG_ERR_INVALID_MARK 校验段缺失或不匹配
*/
static int cfg_check_mark(const cfg_handle_t *handle)
{
    if (handle->sect_count < 2)
    {
        return CFG_ERR_INVALID_MARK;
    }

    const cfg_section_t *head = &handle->sect[0];
    const cfg_section_t *tail = &handle->sect[handle->sect_count - 1];
    if (0 != strcmp(head->name, CFG_MARK_HEAD_SECT) || 0 != strcmp(tail->name, CFG_MARK_TAIL_SECT))
    {
        return CFG_ERR_INVALID_MARK;
    }

    cfg_key_t *head_kv = cfg_find_key(head, CFG_MARK_KEY);
    cfg_key_t *tail_kv = cfg_find_key(tail, CFG_MARK_KEY);
    if (NULL == head_kv || 0 != strcmp(head_kv->value, CFG_MARK_VALUE) || NULL == tail_kv ||
        0 != strcmp(tail_kv->value, CFG_MARK_VALUE))
    {
        return CFG_ERR_INVALID_MARK;
    }
    return CFG_OK;
}

/*!
*  @brief 解析 ini 文件到句柄（调用方已保证句柄为空且未持锁）
*  @param create_if_missing 1=文件不存在时创建空文件并返回 CFG_ERR_EMPTY_FILE
*                         0=文件不存在直接返回 CFG_ERR_FILE_NOT_EXIST
*/
static int cfg_load_ini(cfg_handle_t *handle, const char *path, int create_if_missing)
{
    FILE *fp = fopen(path, "r");
    if (NULL == fp)
    {
        if (!create_if_missing)
        {
            LOG_E(LOG_MODULE_PUB, "[CFG] file %s not exist", path);
            return CFG_ERR_FILE_NOT_EXIST;
        }
        /* 不存在则创建空文件（同 PAR 行为） */
        fp = fopen(path, "w+");
        if (NULL == fp)
        {
            LOG_E(LOG_MODULE_PUB, "[CFG] create %s failed", path);
            return CFG_ERR_OPEN_FILE;
        }
        fclose(fp);

        handle->file = strdup(path);
        if (NULL == handle->file)
        {
            return CFG_ERR_ALLOC;
        }
        LOG_W(LOG_MODULE_PUB, "[CFG] %s not exist, created empty", path);
        return CFG_ERR_EMPTY_FILE;
    }

    char line[CFG_LINE_BUF] = {0};
    char name[CFG_INI_SECTION_NAME_LEN] = {0};
    char value[CFG_INI_KEY_VALUE_LEN] = {0};
    char key[CFG_INI_KEY_NAME_LEN] = {0};
    cfg_section_t *cur = NULL;
    int ret = CFG_OK;
    int line_no = 0;

    while (NULL != fgets(line, sizeof(line), fp))
    {
        line_no++;
        size_t len = strlen(line);
        /* 行超长：格式非法（读掉剩余字符保持文件位置一致后退出） */
        if (len >= sizeof(line) - 1 && '\n' != line[len - 1])
        {
            int ch;
            while ((ch = fgetc(fp)) != '\n' && EOF != ch)
                ;
            LOG_E(LOG_MODULE_PUB, "[CFG] %s line %d too long", path, line_no);
            ret = CFG_ERR_INVALID_FORMAT;
            break;
        }
        while (len > 0 && ('\n' == line[len - 1] || '\r' == line[len - 1]))
        {
            line[--len] = '\0';
        }
        cfg_trim(line);

        /* 空行或整行注释 */
        if ('\0' == line[0] || ';' == line[0] || '#' == line[0])
        {
            continue;
        }

        if ('[' == line[0])
        {
            ret = cfg_parse_section_name(line, name, (int)sizeof(name));
            if (CFG_OK != ret)
            {
                LOG_E(LOG_MODULE_PUB, "[CFG] %s line %d invalid section", path, line_no);
                break;
            }
            cur = cfg_add_section(handle, name);
            if (NULL == cur)
            {
                LOG_E(LOG_MODULE_PUB, "[CFG] add section %s alloc failed", name);
                ret = CFG_ERR_ALLOC;
                break;
            }
        }
        else
        {
            if (NULL == cur)
            {
                LOG_E(LOG_MODULE_PUB, "[CFG] %s line %d key before any section", path, line_no);
                ret = CFG_ERR_INVALID_FORMAT;
                break;
            }
            ret = cfg_parse_key(line, key, (int)sizeof(key), value, (int)sizeof(value));
            if (CFG_OK != ret)
            {
                LOG_E(LOG_MODULE_PUB, "[CFG] %s line %d invalid key", path, line_no);
                break;
            }
            ret = cfg_add_key(cur, key, value);
            if (CFG_OK != ret)
            {
                LOG_E(LOG_MODULE_PUB, "[CFG] add key %s alloc failed", key);
                break;
            }
        }
    }

    fclose(fp);

    if (CFG_OK != ret)
    {
        cfg_free_memory(handle);
        return ret;
    }

    /* 首尾校验段强校验：空文件除外（返回 CFG_ERR_EMPTY_FILE，句柄仍可用） */
    if (handle->sect_count > 0)
    {
        ret = cfg_check_mark(handle);
        if (CFG_OK != ret)
        {
            LOG_E(LOG_MODULE_PUB, "[CFG] %s mark check failed: need head [%s]%s=%s and tail [%s]%s=%s", path,
                  CFG_MARK_HEAD_SECT, CFG_MARK_KEY, CFG_MARK_VALUE, CFG_MARK_TAIL_SECT, CFG_MARK_KEY, CFG_MARK_VALUE);
            cfg_free_memory(handle);
            return ret;
        }
    }

    handle->file = strdup(path);
    if (NULL == handle->file)
    {
        cfg_free_memory(handle);
        return CFG_ERR_ALLOC;
    }

    return (0 == handle->sect_count) ? CFG_ERR_EMPTY_FILE : CFG_OK;
}

/* ============================ 读/写核心（持锁调用） ============================ */

/*! 读取字符串值（缺失只返回默认值，不回写文件） */
static char *cfg_get_value_nl(const cfg_handle_t *handle, const char *section, const char *key, const char *def_val,
                              char *out_buf, int out_size)
{
    if (NULL == out_buf || out_size <= 0 || NULL == section || '\0' == section[0] || NULL == key || '\0' == key[0])
    {
        return NULL;
    }

    const char *src = def_val;
    if (NULL == src)
    {
        src = "";
    }

    cfg_section_t *sect = cfg_find_section(handle, section);
    if (NULL != sect)
    {
        cfg_key_t *kv = cfg_find_key(sect, key);
        if (NULL != kv)
        {
            src = kv->value;
        }
    }

    snprintf(out_buf, out_size, "%s", src);
    return out_buf;
}

/*! 设置字符串值（含只读保护检查），内容相同不标脏 */
static int cfg_set_value_nl(cfg_handle_t *handle, const char *section, const char *key, const char *value)
{
    if (NULL == section || '\0' == section[0] || NULL == key || '\0' == key[0] || NULL == value)
    {
        return CFG_ERR_PARAM;
    }

    /* 长度守卫：拒绝超出 ini 解析上限的名/值，避免写出的文件下次无法回读（重启丢配置） */
    if (strlen(section) >= CFG_INI_SECTION_NAME_LEN || strlen(key) >= CFG_INI_KEY_NAME_LEN ||
        strlen(value) >= CFG_INI_KEY_VALUE_LEN)
    {
        LOG_W(LOG_MODULE_PUB, "[CFG] set [%s]%s rejected: section/key/value exceeds ini length limit", section, key);
        return CFG_ERR_PARAM;
    }

    /* 校验段保留键：禁止改为标记值以外的内容，保证内存与落盘的校验段始终有效 */
    if ((0 == strcmp(section, CFG_MARK_HEAD_SECT) || 0 == strcmp(section, CFG_MARK_TAIL_SECT)) &&
        0 == strcmp(key, CFG_MARK_KEY) && 0 != strcmp(value, CFG_MARK_VALUE))
    {
        LOG_W(LOG_MODULE_PUB, "[CFG] mark key [%s]%s is reserved, set rejected", section, key);
        return CFG_ERR_INVALID_MARK;
    }

    /* 只读保护：key 在保护配置中则忽略本操作（同 PAR customrocfg 行为） */
    if (cfg_is_key_read_only(section, key))
    {
        LOG_W(LOG_MODULE_PUB, "[CFG] key [%s]%s is readonly, set ignored", section, key);
        return CFG_OK;
    }

    cfg_section_t *sect = cfg_find_section(handle, section);
    if (NULL == sect)
    {
        sect = cfg_add_section(handle, section);
        if (NULL == sect)
        {
            return CFG_ERR_ALLOC;
        }
        handle->dirty = 1;
    }

    cfg_key_t *kv = cfg_find_key(sect, key);
    if (NULL == kv)
    {
        int ret = cfg_add_key(sect, key, value);
        if (CFG_OK != ret)
        {
            return ret;
        }
        handle->dirty = 1;
        return CFG_OK;
    }

    if (0 == strcmp(kv->value, value))
    {
        return CFG_OK;
    }
    char *new_val = strdup(value);
    if (NULL == new_val)
    {
        return CFG_ERR_ALLOC;
    }
    free(kv->value);
    kv->value = new_val;
    handle->dirty = 1;
    return CFG_OK;
}

/* ============================ 公开接口：实例管理 ============================ */

/*! 全局单例 */
static cfg_handle_t *g_singleton = NULL;
/*! 单例初始化锁 */
static pthread_mutex_t g_mtx_singleton = PTHREAD_MUTEX_INITIALIZER;

/*! 创建实例（不持锁） */
static cfg_handle_t *cfg_new_handle(int save_soon)
{
    cfg_handle_t *handle = (cfg_handle_t *)calloc(1, sizeof(cfg_handle_t));
    if (NULL == handle)
    {
        return NULL;
    }
    if (0 != pthread_mutex_init(&handle->mtx, NULL))
    {
        free(handle);
        return NULL;
    }
    handle->save_soon = save_soon;
    return handle;
}

cfg_handle_t *cfg_get_instance(void)
{
    pthread_mutex_lock(&g_mtx_singleton);
    if (NULL == g_singleton)
    {
        g_singleton = cfg_new_handle(0); /* 单例默认标脏模式 */
        if (NULL == g_singleton)
        {
            pthread_mutex_unlock(&g_mtx_singleton);
            return NULL;
        }
    }
    pthread_mutex_unlock(&g_mtx_singleton);
    return g_singleton;
}

cfg_handle_t *cfg_new_instance(void)
{
    return cfg_new_handle(1); /* 独立实例默认立即落盘模式 */
}

void cfg_release_instance(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return;
    }
    if (handle == g_singleton)
    {
        LOG_W(LOG_MODULE_PUB, "[CFG] singleton cannot be released");
        return;
    }
    pthread_mutex_lock(&handle->mtx);
    free(handle->file);
    cfg_free_memory(handle);
    pthread_mutex_unlock(&handle->mtx);
    pthread_mutex_destroy(&handle->mtx);
    free(handle);
}

/* ============================ 公开接口：文件加载/卸载 ============================ */

int cfg_load_file(cfg_handle_t *handle, const char *file_name)
{
    if (NULL == handle || NULL == file_name)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    free(handle->file);
    handle->file = NULL;
    cfg_free_memory(handle);
    handle->dirty = 0;
    handle->need_save = 0;
    handle->read_only = 0; /* 读写加载 */
    int ret = cfg_load_ini(handle, file_name, 1);
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_load_file_ro(cfg_handle_t *handle, const char *file_name)
{
    if (NULL == handle || NULL == file_name)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    free(handle->file);
    handle->file = NULL;
    cfg_free_memory(handle);
    handle->dirty = 0;
    handle->need_save = 0;
    int ret = cfg_load_ini(handle, file_name, 0);
    /* 加载成功即标记只读，禁止 cfg_save_file* 写回源文件；失败则不置位 */
    handle->read_only = (CFG_OK == ret || CFG_ERR_EMPTY_FILE == ret) ? 1 : 0;
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_unload_file(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    free(handle->file);
    handle->file = NULL;
    cfg_free_memory(handle);
    handle->dirty = 0;
    handle->need_save = 0;
    handle->read_only = 0;
    pthread_mutex_unlock(&handle->mtx);
    return CFG_OK;
}

/* ============================ 公开接口：读/写 ============================ */

char *cfg_get_value_str(cfg_handle_t *handle, const char *section, const char *key, const char *def_val, char *out_buf,
                        int out_size)
{
    if (NULL == handle)
    {
        return NULL;
    }

    pthread_mutex_lock(&handle->mtx);
    char *ret = cfg_get_value_nl(handle, section, key, def_val, out_buf, out_size);
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_get_value_int(cfg_handle_t *handle, const char *section, const char *key, int def_val)
{
    char value[64] = {0};
    if (NULL == cfg_get_value_str(handle, section, key, NULL, value, (int)sizeof(value)))
    {
        return def_val;
    }
    if ('\0' == value[0])
    {
        return def_val;
    }

    errno = 0;
    long long result = strtoll(value, NULL, 0);
    if (ERANGE == errno || result < INT_MIN || result > INT_MAX)
    {
        return def_val;
    }
    return (int)result;
}

long long cfg_get_value_long(cfg_handle_t *handle, const char *section, const char *key, long long def_val)
{
    char value[64] = {0};
    if (NULL == cfg_get_value_str(handle, section, key, NULL, value, (int)sizeof(value)))
    {
        return def_val;
    }
    if ('\0' == value[0])
    {
        return def_val;
    }

    errno = 0;
    long long result = strtoll(value, NULL, 0);
    if ((LLONG_MIN == result || LLONG_MAX == result) && ERANGE == errno)
    {
        return def_val;
    }
    return result;
}

int cfg_set_value_str(cfg_handle_t *handle, const char *section, const char *key, const char *value)
{
    if (NULL == handle)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    int ret = cfg_set_value_nl(handle, section, key, value);
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_set_value_int(cfg_handle_t *handle, const char *section, const char *key, int num)
{
    char value[32] = {0};
    snprintf(value, sizeof(value), "%d", num);
    return cfg_set_value_str(handle, section, key, value);
}

int cfg_set_value_long(cfg_handle_t *handle, const char *section, const char *key, long long num)
{
    char value[64] = {0};
    snprintf(value, sizeof(value), "%lld", num);
    return cfg_set_value_str(handle, section, key, value);
}

/* ============================ 公开接口：保存 ============================ */

int cfg_save_file_real(cfg_handle_t *handle, int not_need_save_bak)
{
    if (NULL == handle)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);

    if (handle->read_only)
    {
        pthread_mutex_unlock(&handle->mtx);
        LOG_W(LOG_MODULE_PUB, "[CFG] handle is read-only, save rejected");
        return CFG_ERR_READONLY;
    }
    if (handle->forbid_save)
    {
        pthread_mutex_unlock(&handle->mtx);
        LOG_W(LOG_MODULE_PUB, "[CFG] save forbidden, skip");
        return CFG_OK;
    }
    if (handle->bak_lock)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_OK;
    }
    if (NULL == handle->file)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_NOT_LOADED;
    }

    if (!not_need_save_bak)
    {
        cfg_backup_file(handle->file);
    }

    int ret = cfg_write_file_atomically(handle->file, handle);
    if (CFG_OK == ret)
    {
        handle->dirty = 0;
    }
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_save_file(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return CFG_ERR_PARAM;
    }

    int save_now = 0;
    pthread_mutex_lock(&handle->mtx);
    if (handle->read_only)
    {
        pthread_mutex_unlock(&handle->mtx);
        LOG_W(LOG_MODULE_PUB, "[CFG] handle is read-only, save rejected");
        return CFG_ERR_READONLY;
    }
    if (handle->save_soon)
    {
        save_now = 1;
    }
    else
    {
        handle->need_save = 1;
    }
    pthread_mutex_unlock(&handle->mtx);

    return save_now ? cfg_save_file_real(handle, 0) : CFG_OK;
}

int cfg_check_if_need_save_file(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    int need = (handle->need_save && handle->dirty);
    handle->need_save = 0;
    pthread_mutex_unlock(&handle->mtx);

    return need ? cfg_save_file_real(handle, 0) : CFG_OK;
}

int cfg_save_as_file(cfg_handle_t *handle, const char *file_name)
{
    if (NULL == handle || NULL == file_name || '\0' == file_name[0])
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);
    int ret = cfg_write_file_atomically(file_name, handle);
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

void cfg_set_save_soon(cfg_handle_t *handle, int save_soon)
{
    if (NULL == handle)
    {
        return;
    }
    pthread_mutex_lock(&handle->mtx);
    handle->save_soon = save_soon;
    pthread_mutex_unlock(&handle->mtx);
}

void cfg_forbid_save_file(cfg_handle_t *handle, int forbid)
{
    if (NULL == handle)
    {
        return;
    }
    pthread_mutex_lock(&handle->mtx);
    handle->forbid_save = forbid;
    pthread_mutex_unlock(&handle->mtx);
}

void cfg_lock_bak_file(cfg_handle_t *handle, int lock)
{
    if (NULL == handle)
    {
        return;
    }
    pthread_mutex_lock(&handle->mtx);
    handle->bak_lock = lock;
    pthread_mutex_unlock(&handle->mtx);
}

/* ============================ 公开接口：恢复默认/升级合并 ============================ */

int cfg_resume_def_cfg(cfg_handle_t *handle, const char *def_file_name, const char *flag_file)
{
    if (NULL == handle || NULL == def_file_name)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);

    if (NULL == handle->file)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_NOT_LOADED;
    }
    if (handle->read_only)
    {
        pthread_mutex_unlock(&handle->mtx);
        LOG_W(LOG_MODULE_PUB, "[CFG] handle is read-only, resume rejected");
        return CFG_ERR_READONLY;
    }
    if (0 != access(def_file_name, F_OK))
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_FILE_NOT_EXIST;
    }

    /* 加载默认配置到临时实例 */
    cfg_handle_t *def_cfg = cfg_new_handle(1);
    if (NULL == def_cfg)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_ALLOC;
    }
    int ret = cfg_load_file_ro(def_cfg, def_file_name);
    if (CFG_OK != ret)
    {
        /* 默认文件为空(CFG_ERR_EMPTY_FILE)或加载失败均直接返回：避免用空内容覆盖并清空当前配置 */
        cfg_release_instance(def_cfg);
        pthread_mutex_unlock(&handle->mtx);
        return ret;
    }

    /* flag 文件：值为 1 的 key 保留当前值不恢复默认 */
    if (NULL != flag_file && 0 == access(flag_file, F_OK))
    {
        cfg_handle_t *flag_cfg = cfg_new_handle(1);
        if (NULL == flag_cfg)
        {
            cfg_release_instance(def_cfg);
            pthread_mutex_unlock(&handle->mtx);
            return CFG_ERR_ALLOC;
        }
        ret = cfg_load_file_ro(flag_cfg, flag_file);
        if (CFG_OK == ret)
        {
            char value[CFG_INI_KEY_VALUE_LEN] = {0};
            for (int i = 0; i < flag_cfg->sect_count; i++)
            {
                cfg_section_t *sect = &flag_cfg->sect[i];
                for (int j = 0; j < sect->key_count; j++)
                {
                    if (0 != strcmp("1", sect->kv[j].value))
                    {
                        continue;
                    }
                    /* 当前值拷贝到默认配置实例中 */
                    cfg_section_t *cur_sect = cfg_find_section(handle, sect->name);
                    if (NULL == cur_sect)
                    {
                        continue;
                    }
                    cfg_key_t *cur_kv = cfg_find_key(cur_sect, sect->kv[j].name);
                    if (NULL == cur_kv)
                    {
                        continue;
                    }
                    snprintf(value, sizeof(value), "%s", cur_kv->value);
                    cfg_set_value_str(def_cfg, sect->name, sect->kv[j].name, value);
                }
            }
        }
        cfg_release_instance(flag_cfg);
    }

    /* 备份并写默认配置到绑定文件 */
    cfg_backup_file(handle->file);
    ret = cfg_write_file_atomically(handle->file, def_cfg);
    cfg_release_instance(def_cfg);
    if (CFG_OK != ret)
    {
        pthread_mutex_unlock(&handle->mtx);
        return ret;
    }

    /* 重新加载绑定文件 */
    char file_buf[CFG_PATH_LEN] = {0};
    snprintf(file_buf, sizeof(file_buf), "%s", handle->file);
    free(handle->file);
    handle->file = NULL;
    cfg_free_memory(handle);
    handle->dirty = 0;
    handle->need_save = 0;
    handle->read_only = 0; /* 恢复默认后主配置仍为读写 */
    ret = cfg_load_ini(handle, file_buf, 1);
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

int cfg_update_cfg(cfg_handle_t *handle, const char *new_file_name, const char *flag_file)
{
    if (NULL == handle || NULL == new_file_name)
    {
        return CFG_ERR_PARAM;
    }

    pthread_mutex_lock(&handle->mtx);

    if (NULL == handle->file)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_NOT_LOADED;
    }
    if (handle->read_only)
    {
        pthread_mutex_unlock(&handle->mtx);
        LOG_W(LOG_MODULE_PUB, "[CFG] handle is read-only, update rejected");
        return CFG_ERR_READONLY;
    }
    if (0 != access(new_file_name, F_OK))
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_FILE_NOT_EXIST;
    }

    /* 加载新配置到临时实例 */
    cfg_handle_t *new_cfg = cfg_new_handle(1);
    if (NULL == new_cfg)
    {
        pthread_mutex_unlock(&handle->mtx);
        return CFG_ERR_ALLOC;
    }
    int ret = cfg_load_file_ro(new_cfg, new_file_name);
    if (CFG_OK != ret)
    {
        cfg_release_instance(new_cfg);
        pthread_mutex_unlock(&handle->mtx);
        return ret; /* 空文件视为无更新内容，直接报错（同 PAR） */
    }

    /* flag 文件：仅覆盖值为 1 的 key；无 flag 文件则全部覆盖 */
    cfg_handle_t *flag_cfg = NULL;
    if (NULL != flag_file)
    {
        flag_cfg = cfg_new_handle(1);
        if (NULL == flag_cfg)
        {
            cfg_release_instance(new_cfg);
            pthread_mutex_unlock(&handle->mtx);
            return CFG_ERR_ALLOC;
        }
        ret = cfg_load_file_ro(flag_cfg, flag_file);
        if (CFG_OK != ret && CFG_ERR_EMPTY_FILE != ret)
        {
            cfg_release_instance(flag_cfg);
            cfg_release_instance(new_cfg);
            pthread_mutex_unlock(&handle->mtx);
            return ret;
        }
        /* 空标记文件视为“无任何需覆盖项”：后续各 key 取 flag 缺省值 0（不覆盖），不作为错误 */
    }

    /* 合并循环前复位：flag 加载可能返回 CFG_ERR_EMPTY_FILE，不应据此误判最终结果 */
    ret = CFG_OK;
    char value[CFG_INI_KEY_VALUE_LEN] = {0};
    for (int i = 0; i < new_cfg->sect_count; i++)
    {
        cfg_section_t *sect = &new_cfg->sect[i];
        for (int j = 0; j < sect->key_count; j++)
        {
            int covered = 1;
            if (NULL != flag_cfg)
            {
                char flag_buf[16] = {0};
                cfg_get_value_str(flag_cfg, sect->name, sect->kv[j].name, "0", flag_buf, (int)sizeof(flag_buf));
                covered = (0 == strcmp("1", flag_buf));
            }
            if (!covered)
            {
                continue;
            }
            snprintf(value, sizeof(value), "%s", sect->kv[j].value);
            ret = cfg_set_value_nl(handle, sect->name, sect->kv[j].name, value);
            if (CFG_OK != ret)
            {
                break;
            }
        }
        if (CFG_OK != ret)
        {
            break;
        }
    }
    cfg_release_instance(flag_cfg);
    cfg_release_instance(new_cfg);

    if (CFG_OK != ret)
    {
        pthread_mutex_unlock(&handle->mtx);
        return ret;
    }

    /* 备份并落盘合并结果（当前已持锁，直接内联保存逻辑） */
    ret = CFG_OK;
    if (!handle->forbid_save && !handle->bak_lock)
    {
        cfg_backup_file(handle->file);
        ret = cfg_write_file_atomically(handle->file, handle);
        if (CFG_OK == ret)
        {
            handle->dirty = 0;
        }
    }
    pthread_mutex_unlock(&handle->mtx);
    return ret;
}

/* ============================ 公开接口：查询/调试 ============================ */

int cfg_check_section_exist(cfg_handle_t *handle, const char *section)
{
    if (NULL == handle || NULL == section)
    {
        return 0;
    }

    pthread_mutex_lock(&handle->mtx);
    int exist = (NULL != cfg_find_section(handle, section));
    pthread_mutex_unlock(&handle->mtx);
    return exist;
}

int cfg_check_key_exist(cfg_handle_t *handle, const char *section, const char *key)
{
    if (NULL == handle || NULL == section || NULL == key)
    {
        return 0;
    }

    pthread_mutex_lock(&handle->mtx);
    cfg_section_t *sect = cfg_find_section(handle, section);
    int exist = (NULL != sect && NULL != cfg_find_key(sect, key));
    pthread_mutex_unlock(&handle->mtx);
    return exist;
}

int cfg_is_changed(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return 0;
    }

    pthread_mutex_lock(&handle->mtx);
    int changed = handle->dirty;
    pthread_mutex_unlock(&handle->mtx);
    return changed;
}

void cfg_clear_change_flag(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return;
    }
    pthread_mutex_lock(&handle->mtx);
    handle->dirty = 0;
    pthread_mutex_unlock(&handle->mtx);
}

void cfg_print(cfg_handle_t *handle)
{
    if (NULL == handle)
    {
        return;
    }

    pthread_mutex_lock(&handle->mtx);
    printf("\n[CFG] file=%s, sections=%d\n", handle->file ? handle->file : "(null)", handle->sect_count);
    for (int i = 0; i < handle->sect_count; i++)
    {
        cfg_section_t *sect = &handle->sect[i];
        printf("\n[%s]\n", sect->name);
        for (int j = 0; j < sect->key_count; j++)
        {
            printf("%s=%s\n", sect->kv[j].name, sect->kv[j].value);
        }
    }
    pthread_mutex_unlock(&handle->mtx);
}
