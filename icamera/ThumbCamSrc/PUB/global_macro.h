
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
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>

#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/select.h>
#include <sys/stat.h>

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

/* 为了防止内存泄漏和出现野指针的情况
        * 在使用close, fclose和free的时候，尽量使用如下的安全宏，避免出问题
        */
#ifndef SAFE_FREE
#define SAFE_FREE(p)                                                                                                   \
    {                                                                                                                  \
        if ((p) != NULL)                                                                                               \
        {                                                                                                              \
            free((p));                                                                                                 \
            (p) = NULL;                                                                                                \
        }                                                                                                              \
    }
#endif

#ifndef SAFE_FCLOSE
#define SAFE_FCLOSE(fp)                                                                                                \
    {                                                                                                                  \
        if ((fp) != NULL)                                                                                              \
        {                                                                                                              \
            fclose((fp));                                                                                              \
            (fp) = NULL;                                                                                               \
        }                                                                                                              \
    }
#endif

#ifndef SAFE_CLOSE
#define SAFE_CLOSE(fd)                                                                                                 \
    {                                                                                                                  \
        if (((fd)) > 0)                                                                                                \
        {                                                                                                              \
            close(((fd)));                                                                                             \
            ((fd)) = -1;                                                                                               \
        }                                                                                                              \
    }
#endif

#ifndef SAFE_UNLINK
#define SAFE_UNLINK(x)                                                                                                 \
    {                                                                                                                  \
        if (0 == access((x), F_OK))                                                                                    \
        {                                                                                                              \
            unlink((x));                                                                                               \
        }                                                                                                              \
    }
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

#ifndef PRT_TID
#define PRT_TID()                                                                                                      \
    ({                                                                                                                 \
        prctl(PR_SET_NAME, __FUNCTION__, 0, 0, 0);                                                                     \
        FILE *tid_log_fp = NULL;                                                                                       \
        tid_log_fp = fopen("/tmp/.tid_log", "a");                                                                      \
        fprintf(tid_log_fp, "[%s:%d] thread: %s tid: %ld\n", __FILE__, __LINE__, __FUNCTION__, syscall(SYS_gettid));   \
        fclose(tid_log_fp);                                                                                            \
        tid_log_fp = NULL;                                                                                             \
    })

#define PRT_TID_NAME(_NAME_)                                                                                           \
    ({                                                                                                                 \
        prctl(PR_SET_NAME, _NAME_, 0, 0, 0);                                                                           \
        FILE *tid_log_fp = NULL;                                                                                       \
        tid_log_fp = fopen("/tmp/.tid_log", "a");                                                                      \
        fprintf(tid_log_fp, "[%s:%d] thread: %s tid: %ld\n", __FILE__, __LINE__, __FUNCTION__, syscall(SYS_gettid));   \
        fclose(tid_log_fp);                                                                                            \
        tid_log_fp = NULL;                                                                                             \
    })
#endif

#ifndef TimerSeconds
// select实现秒级定时器
static inline void TimerSeconds(unsigned long seconds)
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

#ifndef TimerMilliseconds
// select实现毫秒级别定时器
static inline void TimerMilliseconds(unsigned long mSec)
{
    if (mSec <= 0)
    {
        return;
    }

    int err = -1;
    struct timeval tv = {0, 0};

    tv.tv_sec = mSec / 1000;
    tv.tv_usec = (mSec % 1000) * 1000;

    do
    {
        err = select(0, NULL, NULL, NULL, &tv);
    } while ((err < 0) && (EINTR == errno));
}
#endif

#ifndef TimerMicroseconds
// select实现微妙级别定时器
static inline void TimerMicroseconds(unsigned long uSec)
{
    if (uSec <= 0)
    {
        return;
    }

    int err = -1;
    struct timeval tv = {0, 0};

    tv.tv_sec = uSec / 1000000;
    tv.tv_usec = uSec % 1000000;

    do
    {
        err = select(0, NULL, NULL, NULL, &tv);
    } while ((err < 0) && (EINTR == errno));
}
#endif

/* select精确睡眠(秒) */
#define SelectSleepSec(X) TimerSeconds(X)
/* select精确睡眠(毫秒) */
#define SelectSleepMSec(X) TimerMilliseconds(X)
/* select精确睡眠(微妙) */
#define SelectSleepUSec(X) TimerMicroseconds(X)

#endif /* #ifndef _INC_GLOBAL_MACRO_H_ */
