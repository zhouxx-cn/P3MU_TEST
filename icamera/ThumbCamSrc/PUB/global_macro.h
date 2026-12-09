/*!
    *\file		global_macro.h
    *\brief	    PUB模块，全局宏定义
    */
#ifndef _INC_GLOBAL_MACRO_H_
#define _INC_GLOBAL_MACRO_H_

#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* See feature_test_macros(7) */
#endif

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/select.h>
#include <sys/stat.h>

//==================== 配置开关：TID线程日志写文件，调试打开，生产关闭 ====================
#ifndef TID_LOG_ENABLE
#define TID_LOG_ENABLE 0 /* 1=开启写/tmp/.tid_log调试日志；0=仅设置线程名，不写磁盘 */
#endif

//数据类型定义
#ifndef BOOL
#define BOOL int
#endif

#ifndef NULL
#ifdef __cplusplus
#define NULL 0
#else
#define NULL ((void *)0)
#endif
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef TRUE
#define TRUE 1
#endif

#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

#ifndef RemoveDir
static inline int RemoveDir(const char *dir)
{
    if (NULL == dir)
    {
        fprintf(stderr, "NULL POINTER EXCEPTION!\n");
        return -1;
    }
    char dir_name[512] = {0};
    DIR *dirp = NULL;
    struct dirent *dp = NULL;
    struct stat dir_stat = {0};
    // 参数传递进来的目录不存在，直接返回
    if (0 != access(dir, F_OK))
    {
        return 0;
    }
    // 获取目录属性失败，返回错误
    if (0 > stat(dir, &dir_stat))
    {
        fprintf(stderr, "get directory stat error: %s\n", strerror(errno));
        return -1;
    }
    if (S_ISREG(dir_stat.st_mode)) // 普通文件直接删除
    {
        remove(dir);
    }
    else if (S_ISDIR(dir_stat.st_mode)) // 目录文件，递归删除目录中内容
    {
        dirp = opendir(dir);
        while ((dp = readdir(dirp)) != NULL)
        {
            // 忽略 . 和 ..
            if ((0 == strcmp(".", dp->d_name)) || (0 == strcmp("..", dp->d_name)))
            {
                continue;
            }
            snprintf(dir_name, sizeof(dir_name), "%s/%s", dir, dp->d_name);
            RemoveDir(dir_name); // 递归调用
        }
        closedir(dirp);
        dirp = NULL;
        rmdir(dir); // 删除空目录
    }
    else
    {
        fprintf(stderr, "unknown file type: %s\n", strerror(errno));
    }
    return 0;
}
#endif

#ifndef GetDirSize
static inline int64_t GetDirSize(const char *dir)
{
    if (NULL == dir)
    {
        fprintf(stderr, "NULL POINTER EXCEPTION!\n");
        return -1;
    }
    // 参数传递进来的目录不存在，直接返回
    if (0 != access(dir, F_OK))
    {
        return 0;
    }
    DIR *dp = NULL;
    struct dirent *entry = NULL;
    struct stat statbuf = {0};
    int64_t totalSize = 0;
    if ((dp = opendir(dir)) == NULL)
    {
        fprintf(stderr, "Cannot open dir %s: %s\n", dir, strerror(errno));
        return -1;
    }
    // 先加上自身目录的大小
    lstat(dir, &statbuf);
    totalSize += statbuf.st_size;
    while ((entry = readdir(dp)) != NULL)
    {
        char subdir[512] = {0};
        snprintf(subdir, sizeof(subdir), "%s/%s", dir, entry->d_name);
        lstat(subdir, &statbuf);
        if (S_ISDIR(statbuf.st_mode))
        {
            if (!strcmp(".", entry->d_name) || !strcmp("..", entry->d_name))
            {
                continue;
            }
            int64_t subDirSize = GetDirSize(subdir);
            totalSize += subDirSize;
        }
        else
        {
            totalSize += statbuf.st_size;
        }
    }
    closedir(dp);
    dp = NULL;
    return totalSize;
}
#endif

#ifndef IsDirEmpty
static inline int IsDirEmpty(const char *dir)
{
    if (NULL == dir)
    {
        fprintf(stderr, "NULL POINTER EXCEPTION!\n");
        return -1;
    }
    // 参数传递进来的目录不存在，直接返回
    if (0 != access(dir, F_OK))
    {
        return -1;
    }
    int n = 0;
    DIR *dp = NULL;
    struct dirent *entry = NULL;
    if ((dp = opendir(dir)) == NULL)
    {
        fprintf(stderr, "Cannot open dir %s: %s\n", dir, strerror(errno));
        return -1;
    }
    while ((entry = readdir(dp)) != NULL)
    {
        if (++n > 2)
            break;
    }
    closedir(dp);
    dp = NULL;
    if (n <= 2)
    {
        return 1;
    }
    return 0;
}
#endif

#ifndef CreateFile
static inline int CreateFile(const char *path)
{
    if (NULL == path)
    {
        return -1;
    }
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
    {
        return -1;
    }
    close(fd);
    return 0;
}
#endif

#ifndef CreateDir
static inline int CreateDir(const char *path)
{
    if (NULL == path)
    {
        return -1;
    }
   
    if (0 == mkdir(path, 0755))
    {
        return 0;
    }

    return (EEXIST == errno) ? 0 : -1;;
}
#endif

/** 安全字符串拷贝，防止缓冲区溢出，总是保证末尾'\0' */
#ifndef STR_SAFE_COPY
static inline void STR_SAFE_COPY(char *dst, const char *src, size_t dst_size)
{
    if (dst == NULL || src == NULL || dst_size == 0)
    {
        return;
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}
#endif

/** 字符串拼接安全版 */
#ifndef STR_SAFE_CAT
static inline void STR_SAFE_CAT(char *dst, const char *src, size_t dst_size)
{
    if (dst == NULL || src == NULL || dst_size == 0)
    {
        return;
    }
    size_t cur_len = strlen(dst);
    if (cur_len >= dst_size - 1)
    {
        return;
    }
    strncat(dst, src, dst_size - 1 - cur_len);
}
#endif

/* 为了防止内存泄漏和出现野指针的情况
 * 在使用close, fclose和free的时候，尽量使用如下的安全宏，避免出问题
 * 注意：全部使用 do{}while(0) 包裹，兼容if不带大括号场景
 */
#ifndef SAFE_FREE
#define SAFE_FREE(p)                                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        if ((p) != NULL)                                                                                               \
        {                                                                                                              \
            free((p));                                                                                                 \
            (p) = NULL;                                                                                                \
        }                                                                                                              \
    } while (0)
#endif

#ifndef SAFE_FCLOSE
#define SAFE_FCLOSE(fp)                                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        if ((fp) != NULL)                                                                                              \
        {                                                                                                              \
            fclose((fp));                                                                                              \
            (fp) = NULL;                                                                                               \
        }                                                                                                              \
    } while (0)
#endif

#ifndef SAFE_CLOSE
#define SAFE_CLOSE(fd)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        if ((fd) > 0)                                                                                                  \
        {                                                                                                              \
            close((fd));                                                                                               \
            (fd) = -1;                                                                                                 \
        }                                                                                                              \
    } while (0)
#endif

#ifndef SAFE_UNLINK
// 修复：移除access TOCTOU竞争，直接unlink，忽略文件不存在ENOENT
#define SAFE_UNLINK(x)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        unlink((x));                                                                                                   \
    } while (0)
#endif

#ifndef SAFE_REMOVE
#define SAFE_REMOVE(x) RemoveDir(x)
#endif

#ifndef GET_DIR_SIZE
#define GET_DIR_SIZE(x) GetDirSize(x)
#endif

#ifndef IS_DIR_EMPTY
#define IS_DIR_EMPTY(x) IsDirEmpty(x)
#endif

#ifndef BIT_SET
#define BIT_SET(val, bit) ((val) |= (1U << (bit)))
#endif

#ifndef BIT_CLR
#define BIT_CLR(val, bit) ((val) &= ~(1U << (bit)))
#endif

/** 数组元素个数，禁止用于指针 */
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
#endif

/** 取最大最小，注意参数不要带自增自减表达式 */
#ifndef MIN_VAL
#define MIN_VAL(a, b) (((a) < (b)) ? (a) : (b))
#endif

#ifndef MAX_VAL
#define MAX_VAL(a, b) (((a) > (b)) ? (a) : (b))
#endif

#ifndef PRT_TID
/**
 * @brief 设置线程名称并打印tid调试信息
 * @note prctl PR_SET_NAME 内核线程名最大15字符(含结束符)，超长会截断
 * @note TID_LOG_ENABLE=1才写/tmp/.tid_log；生产建议关闭写文件
 */
#define PRT_TID()                                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        prctl(PR_SET_NAME, __FUNCTION__, 0, 0, 0);                                                                     \
        if (TID_LOG_ENABLE)                                                                                            \
        {                                                                                                              \
            FILE *tid_log_fp = fopen("/tmp/.tid_log", "a");                                                            \
            if (tid_log_fp != NULL)                                                                                    \
            {                                                                                                          \
                fprintf(tid_log_fp, "[%s:%d] thread: %s tid: %ld\n", __FILE__, __LINE__, __FUNCTION__,                 \
                        syscall(SYS_gettid));                                                                          \
                fclose(tid_log_fp);                                                                                    \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)

#define PRT_TID_NAME(_NAME_)                                                                                           \
    do                                                                                                                 \
    {                                                                                                                  \
        prctl(PR_SET_NAME, _NAME_, 0, 0, 0);                                                                           \
        if (TID_LOG_ENABLE)                                                                                            \
        {                                                                                                              \
            FILE *tid_log_fp = fopen("/tmp/.tid_log", "a");                                                            \
            if (tid_log_fp != NULL)                                                                                    \
            {                                                                                                          \
                fprintf(tid_log_fp, "[%s:%d] thread_name:%s tid:%ld\n", __FILE__, __LINE__, (_NAME_),                  \
                        syscall(SYS_gettid));                                                                          \
                fclose(tid_log_fp);                                                                                    \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)
#endif

/**
 * @brief select实现秒级睡眠（业务延时，非硬实时；32bit time_t平台大数值会溢出）
 * @param seconds 睡眠时间，单位s，建议单次不要超过30s
 */
#ifndef timer_seconds
static inline void timer_seconds(unsigned long seconds)
{
    if (seconds <= 0)
    {
        return;
    }
    int err = -1;
    struct timeval tv = {0, 0};
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    do
    {
        err = select(0, NULL, NULL, NULL, &tv);
    } while ((err < 0) && (EINTR == errno));
}
#endif

/**
 * @brief select实现毫秒级睡眠（业务延时，非硬实时）
 * @param m_sec 睡眠时间，单位ms
 */
#ifndef timer_milliseconds
static inline void timer_milliseconds(unsigned long m_sec)
{
    if (m_sec <= 0)
    {
        return;
    }
    int err = -1;
    struct timeval tv = {0, 0};
    tv.tv_sec = m_sec / 1000;
    tv.tv_usec = (m_sec % 1000) * 1000;
    do
    {
        err = select(0, NULL, NULL, NULL, &tv);
    } while ((err < 0) && (EINTR == errno));
}
#endif

/**
 * @brief select实现微秒级睡眠（业务延时，非硬实时）
 * @param u_sec 睡眠时间，单位us；注意32bit time_t下过大入参tv_sec会溢出
 */
#ifndef timer_microseconds
static inline void timer_microseconds(unsigned long u_sec)
{
    if (u_sec <= 0)
    {
        return;
    }
    int err = -1;
    struct timeval tv = {0, 0};
    tv.tv_sec = u_sec / 1000000U;
    tv.tv_usec = u_sec % 1000000U;
    do
    {
        err = select(0, NULL, NULL, NULL, &tv);
    } while ((err < 0) && (EINTR == errno));
}
#endif

// 新蛇形命名宏
#define select_sleep_sec(x) timer_seconds(x)
#define select_sleep_msec(x) timer_milliseconds(x)
#define select_sleep_usec(x) timer_microseconds(x)

#endif /* #ifndef _INC_GLOBAL_MACRO_H_ */