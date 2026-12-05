/**
 * @file    SD.c
 * @brief   拇指相机 SD 卡管理模块
 *
 * 功能范围：
 *   - SD 卡状态检测（无节点 / 非 FAT32 / 读写失败 / 正常）
 *   - 挂载、卸载、FAT32 格式化
 *   - 容量统计（总量 / 已用 / 剩余 / 百分比）
 *   - 目录文件信息链表（按文件名时间戳升序）
 *   - 热拔插管理线程框架
 *
 * 说明：
 *   本文件不引用 sd_ops、Pkg_interface 等模块接口，全部使用标准 POSIX
 *   系统调用自行实现，便于单独移植。
 */

#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE          /* 暴露 mount/umount2/statfs 等接口 */
#endif
#ifndef _BSD_SOURCE
#define _BSD_SOURCE
#endif
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64     /* 32 位平台上支持大于 2GB 的文件 */
#endif

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/mount.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "LogManager.h"
#include "SD.h"

/* ------------------------------------------------------------------------- */
/* 模块内部常量与全局变量                                                    */
/* ------------------------------------------------------------------------- */
#define SD_RW_TEST_SIZE          4096                    /* 读写测试数据量 */
#define SD_HOTPLUG_INTERVAL_SEC  1                       /* 热拔插轮询间隔 */
#define SD_MSDOS_SUPER_MAGIC     0x4D44                  /* FAT 文件系统魔数 */
#define SD_FORMAT_LABEL          "SDCARD"                /* 格式化卷标 */

/* 简单日志宏：如需接入项目日志系统，替换这两个宏即可 */
#define SD_ERR(format...)              LOG_E(LOG_MODULE_SD, format)
#define SD_WRAN(format...)             LOG_W(LOG_MODULE_SD, format)
#define SD_INFO(format...)             LOG_I(LOG_MODULE_SD, format)
#define SD_DBG(format...)              LOG_D(LOG_MODULE_SD, format)

/* SD 卡管理结构体（全局唯一） */
static SD_CardInfo_t  g_sd_info;

/* 模块当前持有的文件链表（由 SD_GetFileList 生成，SD_Destory 释放） */
static SD_FileInfo_t *g_sd_file_list = NULL;

/* 保护 g_sd_info / g_sd_file_list 的互斥锁 */
static pthread_mutex_t g_sd_lock = PTHREAD_MUTEX_INITIALIZER;

/* 热拔插线程控制 */
static pthread_t      g_sd_hotplug_tid;
static volatile int   g_sd_hotplug_run     = 0;
static volatile int   g_sd_hotplug_started = 0;

/* 设备节点与挂载点（预留可配置入口） */
static const char *g_sd_dev_node   = SD_DEV_NODE_DEFAULT;
static const char *g_sd_mount_path = SD_MOUNT_PATH_DEFAULT;

/* 读写测试缓冲区（固定 4KB，避免频繁 malloc） */
static unsigned char g_sd_rw_buf[SD_RW_TEST_SIZE];

/* ------------------------------------------------------------------------- */
/* 内部辅助函数                                                              */
/* ------------------------------------------------------------------------- */

static uint16_t sd_rd16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t sd_rd32(const unsigned char *p)
{
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/*
 * 递归创建目录（类似 mkdir -p）。
 * @return 0=成功，-1=失败
 */
static int sd_mkdir_p(const char *path)
{
    char   tmp[SD_FILE_PATH_MAX];
    size_t len = 0;
    char  *p   = NULL;

    if ((NULL == path) || ('\0' == path[0]))
    {
        return -1;
    }

    len = strlen(path);
    if (len >= sizeof(tmp))
    {
        return -1;
    }

    memcpy(tmp, path, len + 1);

    for (p = tmp + 1; '\0' != *p; p++)
    {
        if ('/' == *p)
        {
            *p = '\0';
            if ((mkdir(tmp, 0777) != 0) && (EEXIST != errno))
            {
                return -1;
            }
            *p = '/';
        }
    }

    if ((mkdir(tmp, 0777) != 0) && (EEXIST != errno))
    {
        return -1;
    }

    return 0;
}

/*
 * 通过 /proc/mounts 判断 SD 挂载点是否已挂载。
 * @return 1=已挂载，0=未挂载
 */
static int sd_is_mounted(void)
{
    FILE *fp   = NULL;
    char  dev[256];
    char  mnt[SD_FILE_PATH_MAX];
    char  fstype[64];
    int   found = 0;

    fp = fopen("/proc/mounts", "r");
    if (NULL == fp)
    {
        return 0;
    }

    while (fscanf(fp, "%255s %511s %63s %*[^\n]\n", dev, mnt, fstype) == 3)
    {
        if (0 == strcmp(mnt, g_sd_mount_path))
        {
            found = 1;
            break;
        }
    }

    (void)fclose(fp);
    return found;
}

/*
 * 读取 SD 卡引导扇区，判断是否为 FAT32。
 * @return 1=FAT32，0=非 FAT32，-1=无法读取（无权限/无设备）
 */
static int sd_probe_fat32(const char *dev)
{
    int            fd   = -1;
    ssize_t        n    = 0;
    unsigned char  boot[512];
    uint16_t       bytes_per_sector = 0;
    uint16_t       root_entries     = 0;
    uint16_t       fat_size16       = 0;
    uint32_t       fat_size32       = 0;

    fd = open(dev, O_RDONLY);
    if (fd < 0)
    {
        return -1;
    }

    n = read(fd, boot, sizeof(boot));
    (void)close(fd);

    if (n != (ssize_t)sizeof(boot))
    {
        return -1;
    }

    /* 引导扇区必须以跳转指令开头 */
    if ((0xEB != boot[0]) && (0xE9 != boot[0]))
    {
        return 0;
    }

    bytes_per_sector = sd_rd16(boot + 11);
    root_entries     = sd_rd16(boot + 17);
    fat_size16       = sd_rd16(boot + 22);
    fat_size32       = sd_rd32(boot + 36);

    /* FAT32 特征：512 字节扇区、根目录项为 0、FATSz16 为 0、FATSz32 非 0 */
    if (512 != bytes_per_sector)
    {
        return 0;
    }
    if (0 != root_entries)
    {
        return 0;
    }
    if (0 != fat_size16)
    {
        return 0;
    }
    if (0 == fat_size32)
    {
        return 0;
    }
    if (0 != memcmp(boot + 82, "FAT32", 5))
    {
        return 0;
    }

    return 1;
}

/*
 * 挂载 SD 卡（vfat）。
 * @return SD_OK / SD_ERR_IO
 */
static int sd_mount(void)
{
    if (sd_is_mounted())
    {
        return SD_OK;
    }

    if (sd_mkdir_p(g_sd_mount_path) != 0)
    {
        SD_ERR("create mount point %s failed: %s\n", g_sd_mount_path, strerror(errno));
        return SD_ERR_IO;
    }

    if (0 != mount(g_sd_dev_node, g_sd_mount_path, "vfat", 0, "errors=continue"))
    {
        SD_ERR("mount %s -> %s failed: %s\n",
               g_sd_dev_node, g_sd_mount_path, strerror(errno));
        return SD_ERR_IO;
    }

    SD_DBG("mount %s -> %s success\n", g_sd_dev_node, g_sd_mount_path);
    return SD_OK;
}

/*
 * 卸载 SD 卡（MNT_DETACH 保证忙时也能安全卸载）。
 * @return SD_OK / SD_ERR_IO
 */
static int sd_unmount(void)
{
    if (!sd_is_mounted())
    {
        return SD_OK;
    }

    if (0 != umount2(g_sd_mount_path, MNT_DETACH))
    {
        SD_ERR("umount %s failed: %s\n", g_sd_mount_path, strerror(errno));
        return SD_ERR_IO;
    }

    SD_DBG("umount %s success\n", g_sd_mount_path);
    return SD_OK;
}

/*
 * 释放整条文件链表。
 */
static void sd_free_list(SD_FileInfo_t *head)
{
    SD_FileInfo_t *next = NULL;

    while (NULL != head)
    {
        next = head->next;
        free(head);
        head = next;
    }
}

/*
 * 从文件名中提取 12 位时间戳（形如 202611301200）。
 * @return 时间戳数值；未找到返回 UINT64_MAX（排序时排到最后）
 */
static uint64_t sd_name_timestamp(const char *name)
{
    int      i = 0;
    int      j = 0;
    uint64_t val = 0;

    if (NULL == name)
    {
        return UINT64_MAX;
    }

    for (i = 0; '\0' != name[i]; i++)
    {
        if ((name[i] < '0') || (name[i] > '9'))
        {
            continue;
        }

        val = 0;
        for (j = 0; j < 12; j++)
        {
            if ((name[i + j] < '0') || (name[i + j] > '9'))
            {
                break;
            }
            val = val * 10ULL + (uint64_t)(name[i + j] - '0');
        }

        if (12 == j)
        {
            return val;
        }
    }

    return UINT64_MAX;
}

/*
 * 将节点按“时间戳升序、同名时间戳按文件名升序”插入链表。
 */
static void sd_list_insert_sorted(SD_FileInfo_t **phead, SD_FileInfo_t *node)
{
    SD_FileInfo_t **pp  = phead;
    uint64_t        nts = sd_name_timestamp(node->name);
    uint64_t        cts = 0;

    while (NULL != *pp)
    {
        cts = sd_name_timestamp((*pp)->name);
        if ((nts < cts) ||
            ((nts == cts) && (strcmp(node->name, (*pp)->name) < 0)))
        {
            break;
        }
        pp = &((*pp)->next);
    }

    node->next = *pp;
    *pp = node;
}

/* ------------------------------------------------------------------------- */
/* 对外接口实现                                                              */
/* ------------------------------------------------------------------------- */

/*
 * SD 卡格式校验：判断节点是否存在、是否为 FAT32。
 * 自动更新 g_sd_info.status 与 g_sd_info.type。
 */
int SD_TypeCheck(void)
{
    int            ret   = SD_OK;
    int            probe = -1;
    int            is_fat32 = 0;
    struct statfs  fs;

    pthread_mutex_lock(&g_sd_lock);

    memset(g_sd_info.type, 0, sizeof(g_sd_info.type));

    /* 1. 设备节点是否存在 */
    if (0 != access(g_sd_dev_node, F_OK))
    {
        g_sd_info.status = SD_STATUS_NO_NODE;
        (void)snprintf(g_sd_info.type, sizeof(g_sd_info.type), "%s", "NONE");
        ret = SD_ERR_NO_SD;
        goto out;
    }

    /* 2. 优先读取引导扇区精确判断 FAT32；读不到时退回 statfs 魔数判断 */
    probe = sd_probe_fat32(g_sd_dev_node);
    if (1 == probe)
    {
        is_fat32 = 1;
    }
    else if (-1 == probe)
    {
        if ((0 == statfs(g_sd_mount_path, &fs)) &&
            ((unsigned long)fs.f_type == (unsigned long)SD_MSDOS_SUPER_MAGIC))
        {
            /* statfs 魔数只能区分 FAT 系列，无法确认是否 32 位，
             * 无权限读引导扇区时按 FAT32 处理，后续读写测试兜底。 */
            is_fat32 = 1;
        }
    }
    else
    {
        /* probe == 0：明确不是 FAT32 */
        is_fat32 = 0;
    }

    if (is_fat32)
    {
        g_sd_info.status = SD_STATUS_NORMAL;
        (void)snprintf(g_sd_info.type, sizeof(g_sd_info.type), "%s", "FAT32");
    }
    else
    {
        g_sd_info.status = SD_STATUS_BAD_FORMAT;
        (void)snprintf(g_sd_info.type, sizeof(g_sd_info.type), "%s", "UNKNOWN");
        ret = SD_ERR_NOT_FAT32;
    }

out:
    pthread_mutex_unlock(&g_sd_lock);
    return ret;
}

/*
 * SD 卡状态检查：节点 + 挂载 + 4KB 读写测试。
 */
int SD_StatusCheck(void)
{
    char    test_path[SD_FILE_PATH_MAX];
    int     fd      = -1;
    int     ret     = SD_OK;
    ssize_t n       = 0;
    ssize_t total   = 0;
    int     i       = 0;
    int     writable = 0;

    pthread_mutex_lock(&g_sd_lock);
    writable = (SD_STATUS_BAD_FORMAT != g_sd_info.status);
    pthread_mutex_unlock(&g_sd_lock);

    /* 1. 节点存在性 */
    if (0 != access(g_sd_dev_node, F_OK))
    {
        pthread_mutex_lock(&g_sd_lock);
        g_sd_info.status = SD_STATUS_NO_NODE;
        pthread_mutex_unlock(&g_sd_lock);
        SD_ERR("sd node %s not found\n", g_sd_dev_node);
        return SD_ERR_NO_SD;
    }

    /* 2. 挂载状态 */
    if (!sd_is_mounted())
    {
        SD_ERR("sd not mounted on %s\n", g_sd_mount_path);
        return SD_ERR_NOT_MOUNT;
    }

    /* 3. 读写功能测试 */
    if (snprintf(test_path, sizeof(test_path), "%s/.sd_rw_test", g_sd_mount_path)
        >= (int)sizeof(test_path))
    {
        return SD_ERR_IO;
    }

    for (i = 0; i < SD_RW_TEST_SIZE; i++)
    {
        g_sd_rw_buf[i] = (unsigned char)(i & 0xFF);
    }

    fd = open(test_path, O_CREAT | O_TRUNC | O_RDWR, 0644);
    if (fd < 0)
    {
        SD_ERR("open %s failed: %s\n", test_path, strerror(errno));
        ret = SD_ERR_IO;
        goto rw_fail;
    }

    n = write(fd, g_sd_rw_buf, SD_RW_TEST_SIZE);
    if (n != SD_RW_TEST_SIZE)
    {
        SD_ERR("write %s failed: %s\n", test_path, strerror(errno));
        ret = SD_ERR_IO;
        goto rw_fail;
    }

    if (0 != fsync(fd))
    {
        SD_ERR("fsync %s failed: %s\n", test_path, strerror(errno));
        ret = SD_ERR_IO;
        goto rw_fail;
    }

    if ((off_t)-1 == lseek(fd, 0, SEEK_SET))
    {
        ret = SD_ERR_IO;
        goto rw_fail;
    }

    memset(g_sd_rw_buf, 0, sizeof(g_sd_rw_buf));
    while (total < SD_RW_TEST_SIZE)
    {
        n = read(fd, g_sd_rw_buf + total, (size_t)(SD_RW_TEST_SIZE - total));
        if (n < 0)
        {
            if (EINTR == errno)
            {
                continue;
            }
            ret = SD_ERR_IO;
            goto rw_fail;
        }
        if (0 == n)
        {
            break;
        }
        total += n;
    }

    if (total != SD_RW_TEST_SIZE)
    {
        ret = SD_ERR_IO;
        goto rw_fail;
    }

    for (i = 0; i < SD_RW_TEST_SIZE; i++)
    {
        if (g_sd_rw_buf[i] != (unsigned char)(i & 0xFF))
        {
            SD_ERR("sd rw verify failed at %d\n", i);
            ret = SD_ERR_IO;
            goto rw_fail;
        }
    }

    (void)close(fd);
    fd = -1;
    (void)unlink(test_path);

    /* 读写正常：若格式本身不是 FAT32，则保留格式错误状态 */
    pthread_mutex_lock(&g_sd_lock);
    if (writable)
    {
        g_sd_info.status = SD_STATUS_NORMAL;
    }
    pthread_mutex_unlock(&g_sd_lock);

    SD_DBG("sd status check ok\n");
    return SD_OK;

rw_fail:
    if (fd >= 0)
    {
        (void)close(fd);
    }
    (void)unlink(test_path);

    pthread_mutex_lock(&g_sd_lock);
    g_sd_info.status = SD_STATUS_RW_FAIL;
    pthread_mutex_unlock(&g_sd_lock);

    return ret;
}

/*
 * 容量计算：读取 statfs 数据并同步到管理结构体。
 */
int SD_CapacityCheck(void)
{
    struct statfs fs;
    uint64_t      frsize   = 0;
    uint64_t      total    = 0;
    uint64_t      free_blk = 0;
    uint64_t      used     = 0;
    uint64_t      avail    = 0;
    uint8_t       used_pct = 0;

    if (!sd_is_mounted())
    {
        return SD_ERR_NOT_MOUNT;
    }

    memset(&fs, 0, sizeof(fs));
    if (0 != statfs(g_sd_mount_path, &fs))
    {
        SD_ERR("statfs %s failed: %s\n", g_sd_mount_path, strerror(errno));
        return SD_ERR_IO;
    }

    frsize = (0 != fs.f_frsize) ? (uint64_t)fs.f_frsize : (uint64_t)fs.f_bsize;
    if (0 == frsize)
    {
        return SD_ERR_IO;
    }

    total    = (uint64_t)fs.f_blocks * frsize;
    free_blk = (uint64_t)fs.f_bfree * frsize;
    avail    = (uint64_t)fs.f_bavail * frsize;

    used = (total > free_blk) ? (total - free_blk) : 0;

    if (total > 0)
    {
        used_pct = (uint8_t)((used * 100ULL) / total);
        if (used_pct > 100)
        {
            used_pct = 100;
        }
    }

    pthread_mutex_lock(&g_sd_lock);
    g_sd_info.total_capacity = total;
    g_sd_info.used_capacity  = used;
    g_sd_info.free_capacity  = avail;
    g_sd_info.used_percent   = used_pct;
    g_sd_info.free_percent   = (uint8_t)(100 - used_pct);
    pthread_mutex_unlock(&g_sd_lock);

    SD_DBG("capacity: total=%llu used=%llu free=%llu used%%=%u\n",
           (unsigned long long)total, (unsigned long long)used,
           (unsigned long long)avail, (unsigned int)used_pct);

    return SD_OK;
}

/*
 * 容量对外获取接口。
 */
int SD_GetCapacity(SD_CapacityInfo_t *out_cap_info)
{
    if (NULL == out_cap_info)
    {
        return SD_ERR_PARAM;
    }

    memset(out_cap_info, 0, sizeof(*out_cap_info));

    pthread_mutex_lock(&g_sd_lock);
    out_cap_info->total_capacity = g_sd_info.total_capacity;
    out_cap_info->used_capacity  = g_sd_info.used_capacity;
    out_cap_info->free_capacity  = g_sd_info.free_capacity;
    out_cap_info->used_percent   = g_sd_info.used_percent;
    out_cap_info->free_percent   = g_sd_info.free_percent;
    pthread_mutex_unlock(&g_sd_lock);

    return SD_OK;
}

/*
 * 模块创建：
 *   结构体全量初始化 -> 格式校验 -> 挂载 -> 状态检查 -> 初始化文件链表
 */
int SD_Creat(void)
{
    int type_ret   = SD_OK;
    int mount_ret  = SD_OK;
    int status_ret = SD_OK;

    /* 1. 结构体全量初始化 */
    pthread_mutex_lock(&g_sd_lock);
    memset(&g_sd_info, 0, sizeof(g_sd_info));
    g_sd_info.status = SD_STATUS_NO_NODE;
    (void)snprintf(g_sd_info.type, sizeof(g_sd_info.type), "%s", "UNKNOWN");
    (void)snprintf(g_sd_info.mount_path, sizeof(g_sd_info.mount_path), "%s", g_sd_mount_path);

    /* 初始化文件管理链表（释放旧链表） */
    sd_free_list(g_sd_file_list);
    g_sd_file_list = NULL;
    pthread_mutex_unlock(&g_sd_lock);

    /* 2. 文件系统格式校验 */
    type_ret = SD_TypeCheck();
    if (SD_ERR_NO_SD == type_ret)
    {
        SD_ERR("sd card not inserted\n");
        return SD_ERR_NO_SD;
    }
	printf("[CYADD] -----1------\n");
    /* 3. 挂载 */
    mount_ret = sd_mount();
	printf("[CYADD] -----2------\n");

    /* 4. 基础状态判断（未挂载成功则跳过读写测试） */
    if (SD_OK == mount_ret)
    {
        status_ret = SD_StatusCheck();
        (void)SD_CapacityCheck();
    }
	printf("[CYADD] -----3------\n");

    if (SD_OK != mount_ret)
    {
        return mount_ret;
    }
	printf("[CYADD] -----4------\n");

    if (SD_ERR_NOT_FAT32 == type_ret)
    {
        return SD_ERR_NOT_FAT32;
    }
	printf("[CYADD] -----5------\n");

    return status_ret;
}

/*
 * 模块销毁：卸载、释放链表、反初始化。
 */
int SD_Destory(void)
{
    SD_FileInfo_t *list = NULL;

    /* 先摘下链表再释放，避免长时间持锁 */
    pthread_mutex_lock(&g_sd_lock);
    list = g_sd_file_list;
    g_sd_file_list = NULL;
    pthread_mutex_unlock(&g_sd_lock);

    sd_free_list(list);

    (void)sd_unmount();

    pthread_mutex_lock(&g_sd_lock);
    memset(&g_sd_info, 0, sizeof(g_sd_info));
    g_sd_info.status = SD_STATUS_NO_NODE;
    (void)snprintf(g_sd_info.type, sizeof(g_sd_info.type), "%s", "NONE");
    pthread_mutex_unlock(&g_sd_lock);

    SD_DBG("sd module destroyed\n");
    return SD_OK;
}

/*
 * 初始化：创建模块并拉起热拔插线程。
 */
int SD_Init(void)
{
    int ret = SD_OK;

    ret = SD_Creat();
	printf("[CYADD] SD======0=====\n");
    pthread_mutex_lock(&g_sd_lock);
    if (!g_sd_hotplug_started)
    {
    printf("[CYADD] SD======1=====\n");
        g_sd_hotplug_run = 1;
        if (0 != pthread_create(&g_sd_hotplug_tid, NULL, SD_HotPlugThread, NULL))
        {
        	printf("[CYADD] SD======2=====\n");
            g_sd_hotplug_run = 0;
            pthread_mutex_unlock(&g_sd_lock);
            SD_ERR("create hotplug thread failed\n");
            (void)SD_Destory();   /* 线程失败回滚已创建资源 */
            return SD_ERR_THREAD;
        }
        g_sd_hotplug_started = 1;
		printf("[CYADD] SD======3=====\n");
    }
	printf("[CYADD] SD======4=====\n");
    pthread_mutex_unlock(&g_sd_lock);
	printf("[CYADD] SD======5=====\n");
    return ret;
}

/*
 * 反初始化：安全停止热拔插线程后销毁资源。
 */
int SD_Uninit(void)
{
    int started = 0;

    pthread_mutex_lock(&g_sd_lock);
    started = g_sd_hotplug_started;
    g_sd_hotplug_started = 0;
    g_sd_hotplug_run     = 0;
    pthread_mutex_unlock(&g_sd_lock);

    if (started)
    {
        if (0 != pthread_join(g_sd_hotplug_tid, NULL))
        {
            SD_ERR("join hotplug thread failed: %s\n", strerror(errno));
        }
    }

    return SD_Destory();
}

/*
 * 热拔插管理线程（框架）。
 *
 * 预留检测逻辑说明：
 *   1. 轮询 access(g_sd_dev_node, F_OK) 判断节点出现/消失；
 *   2. 状态变化时调用 SD_TypeCheck() / SD_StatusCheck() / SD_CapacityCheck()；
 *   3. SD 卡拔出时更新 status = SD_STATUS_NO_NODE；
 *   4. 插入后自动挂载并刷新容量。
 * 当前版本仅保留线程框架，检测逻辑待后续补充。
 */
void *SD_HotPlugThread(void *arg)
{
    (void)arg;

    SD_DBG("hotplug thread started\n");

    while (g_sd_hotplug_run)
    {
        /* TODO: 此处补充 SD 卡热拔插检测逻辑 */
        sleep(SD_HOTPLUG_INTERVAL_SEC);
    }

    SD_DBG("hotplug thread exited\n");
    return NULL;
}

/*
 * 格式化 SD 卡为 FAT32。
 *
 * 说明：不同平台格式化工具不同，这里调用系统 mkfs.vfat。
 *       产品化时可替换为厂商提供的格式化接口。
 */
int SD_Format(void)
{
    char cmd[256];
    int  rc      = 0;
    int  cmd_len = 0;

    if (0 != access(g_sd_dev_node, F_OK))
    {
        SD_ERR("sd node %s not found, can not format\n", g_sd_dev_node);
        return SD_ERR_NO_SD;
    }

    /* 格式化前必须卸载，避免设备忙 */
    (void)sd_unmount();

    cmd_len = snprintf(cmd, sizeof(cmd),
                       "mkfs.vfat -F 32 -n %s %s",
                       SD_FORMAT_LABEL, g_sd_dev_node);
    if ((cmd_len < 0) || (cmd_len >= (int)sizeof(cmd)))
    {
        return SD_ERR_IO;
    }

    rc = system(cmd);
    if (rc == -1)
    {
        SD_ERR("run format cmd failed: %s\n", strerror(errno));
        return SD_ERR_IO;
    }

    if (!WIFEXITED(rc) || (0 != WEXITSTATUS(rc)))
    {
        SD_ERR("format cmd exit code=%d\n", WEXITSTATUS(rc));
        return SD_ERR_IO;
    }

    if (SD_OK != sd_mount())
    {
        return SD_ERR_IO;
    }

    (void)SD_TypeCheck();
    (void)SD_CapacityCheck();

    if (SD_STATUS_NORMAL != g_sd_info.status)
    {
        return SD_ERR_NOT_FAT32;
    }

    SD_DBG("sd format success\n");
    return SD_OK;
}

/*
 * 获取目录下的文件信息链表，按文件名中的 12 位时间戳升序。
 * 链表由模块持有，下次调用或 SD_Destory 时自动释放。
 */
SD_FileInfo_t *SD_GetFileList(const char *path)
{
    DIR           *dir  = NULL;
    struct dirent *de   = NULL;
    struct stat    st;
    SD_FileInfo_t *head = NULL;
    SD_FileInfo_t *node = NULL;
    SD_FileInfo_t *old  = NULL;
    char           full_path[SD_FILE_PATH_MAX];

    if ((NULL == path) || ('\0' == path[0]))
    {
        SD_ERR("invalid path\n");
        return NULL;
    }

    /* 释放上一次生成的链表 */
    pthread_mutex_lock(&g_sd_lock);
    old = g_sd_file_list;
    g_sd_file_list = NULL;
    pthread_mutex_unlock(&g_sd_lock);
    sd_free_list(old);

    dir = opendir(path);
    if (NULL == dir)
    {
        SD_ERR("opendir %s failed: %s\n", path, strerror(errno));
        return NULL;
    }

    while (NULL != (de = readdir(dir)))
    {
        if ((0 == strcmp(de->d_name, ".")) || (0 == strcmp(de->d_name, "..")))
        {
            continue;
        }

        if (snprintf(full_path, sizeof(full_path), "%s/%s", path, de->d_name)
            >= (int)sizeof(full_path))
        {
            continue;
        }

        memset(&st, 0, sizeof(st));
        if (0 != stat(full_path, &st))
        {
            continue;
        }

        if (!S_ISREG(st.st_mode))
        {
            continue;
        }

        node = (SD_FileInfo_t *)malloc(sizeof(SD_FileInfo_t));
        if (NULL == node)
        {
            SD_ERR("malloc file node failed\n");
            closedir(dir);
            sd_free_list(head);
            return NULL;
        }

        memset(node, 0, sizeof(*node));
        (void)snprintf(node->name, sizeof(node->name), "%s", de->d_name);
        (void)snprintf(node->path, sizeof(node->path), "%s", full_path);
        node->size = (uint64_t)st.st_size;
        node->next = NULL;

        sd_list_insert_sorted(&head, node);
    }

    (void)closedir(dir);

    /* 保存为模块当前链表，供后续释放 */
    pthread_mutex_lock(&g_sd_lock);
    g_sd_file_list = head;
    pthread_mutex_unlock(&g_sd_lock);

    return head;
}

/*
 * 主动释放 SD_GetFileList 返回的链表。
 */
void SD_FreeFileList(SD_FileInfo_t *head)
{
    int owned = 0;

    if (NULL == head)
    {
        return;
    }

    pthread_mutex_lock(&g_sd_lock);
    if (head == g_sd_file_list)
    {
        g_sd_file_list = NULL;
        owned = 1;
    }
    pthread_mutex_unlock(&g_sd_lock);

    (void)owned;
    sd_free_list(head);
}
