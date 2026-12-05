/**
 * @file    SD.h
 * @brief   拇指相机 SD 卡管理模块对外接口定义
 *
 * 本模块独立实现 SD 卡状态检测、挂载/卸载、格式化、容量统计、
 * 文件列表获取与热拔插线程管理，不依赖 sd_ops / Pkg_interface 等模块。
 */

#ifndef __SD_MODULE_H__
#define __SD_MODULE_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------------- */
/* 可配置参数（按实际硬件/产品修改即可）                                     */
/* ------------------------------------------------------------------------- */
#ifndef SD_DEV_NODE_DEFAULT
#define SD_DEV_NODE_DEFAULT     "/dev/mmcblk0p1"   /* SD 卡块设备节点 */
#endif

#ifndef SD_MOUNT_PATH_DEFAULT
#define SD_MOUNT_PATH_DEFAULT   "/tmp/app/disk/mmcblk0p1" /* 挂载点 */
#endif

#define SD_FILE_NAME_MAX        256    /* 文件名最大长度（含 '\0'） */
#define SD_FILE_PATH_MAX        512    /* 文件绝对路径最大长度（含 '\0'） */
#define SD_TYPE_MAX             16     /* 文件系统类型字符串长度 */
#define SD_MOUNT_PATH_MAX       128    /* 挂载路径字符串长度 */

/* ------------------------------------------------------------------------- */
/* SD 卡状态枚举                                                             */
/* ------------------------------------------------------------------------- */
typedef enum tagSdStatus
{
    SD_STATUS_NORMAL      = 0,  /* 正常：可读可写 */
    SD_STATUS_NO_NODE     = 1,  /* 无节点：设备识别不到 SD 卡 */
    SD_STATUS_BAD_FORMAT  = 2,  /* 格式不正确：非 FAT32 */
    SD_STATUS_RW_FAIL     = 3   /* 读写失败 */
} SD_Status_e;

/* ------------------------------------------------------------------------- */
/* 统一返回状态码                                                           */
/* ------------------------------------------------------------------------- */
typedef enum tagSdRet
{
    SD_OK               = 0,    /* 成功 */
    SD_ERR_PARAM        = -1,   /* 入参非法 */
    SD_ERR_NOT_MOUNT    = -2,   /* SD 卡未挂载 */
    SD_ERR_NO_SD        = -3,   /* SD 卡不存在（无节点） */
    SD_ERR_IO           = -4,   /* 系统调用/读写失败 */
    SD_ERR_NOMEM        = -5,   /* 内存申请失败 */
    SD_ERR_THREAD       = -6,   /* 线程创建/退出异常 */
    SD_ERR_NOT_FAT32    = -7,   /* 文件系统不是 FAT32 */
    SD_ERR_NOT_SUPPORT  = -8    /* 当前环境不支持该操作 */
} SD_Ret_e;

/* ------------------------------------------------------------------------- */
/* SD 卡管理结构体                                                           */
/* ------------------------------------------------------------------------- */
typedef struct tagSdCardInfo
{
    SD_Status_e status;                        /* SD 卡当前状态 */
    char        type[SD_TYPE_MAX];              /* 文件系统格式，如 "FAT32" */
    char        mount_path[SD_MOUNT_PATH_MAX];  /* 系统挂载路径 */
    uint64_t    total_capacity;                 /* 总容量（字节） */
    uint64_t    used_capacity;                  /* 已使用容量（字节） */
    uint8_t     used_percent;                   /* 已使用百分比 0~100 */
    uint64_t    free_capacity;                  /* 剩余可用容量（字节） */
    uint8_t     free_percent;                   /* 剩余百分比 0~100 */
} SD_CardInfo_t;

/* ------------------------------------------------------------------------- */
/* 文件信息链表节点                                                          */
/* 链表默认按文件名中的 12 位时间戳（如 202611301200）升序排序               */
/* ------------------------------------------------------------------------- */
typedef struct tagSdFileInfo
{
    char                  name[SD_FILE_NAME_MAX]; /* 文件名称 */
    uint64_t              size;                   /* 文件大小（字节） */
    char                  path[SD_FILE_PATH_MAX]; /* 文件绝对路径 */
    struct tagSdFileInfo *next;                   /* 下一个节点 */
} SD_FileInfo_t;

/* 容量对外输出结构体 */
typedef struct tagSdCapacityInfo
{
    uint64_t total_capacity;
    uint64_t used_capacity;
    uint64_t free_capacity;
    uint8_t  used_percent;
    uint8_t  free_percent;
} SD_CapacityInfo_t;

/* ------------------------------------------------------------------------- */
/* 对外接口                                                                  */
/* ------------------------------------------------------------------------- */

/**
 * @brief 设备启动/唤醒时调用：创建 SD 模块并拉起热拔插管理线程
 * @return SD_OK / 错误码
 */
int SD_Init(void);

/**
 * @brief 设备挂起时调用：停止热拔插线程并销毁 SD 资源
 * @return SD_OK / 错误码
 */
int SD_Uninit(void);

/**
 * @brief 模块创建：结构体初始化 + 格式校验 + 挂载 + 状态检查 + 链表初始化
 * @return SD_OK / 错误码
 */
int SD_Creat(void);

/**
 * @brief 模块销毁：卸载 SD 卡、释放文件链表、结构体反初始化
 * @return SD_OK / 错误码
 */
int SD_Destory(void);

/**
 * @brief SD 卡状态检查：节点存在性 + 挂载状态 + 读写功能测试
 * @return SD_OK / 错误码
 */
int SD_StatusCheck(void);

/**
 * @brief 文件系统格式校验：判断是否为 FAT32，更新 status 与 type
 * @return SD_OK / SD_ERR_NO_SD / SD_ERR_NOT_FAT32
 */
int SD_TypeCheck(void);

/**
 * @brief 将 SD 卡格式化为 FAT32，并重新挂载、刷新状态与容量
 * @return SD_OK / 错误码
 */
int SD_Format(void);

/**
 * @brief 热拔插管理线程入口（当前版本为框架，检测逻辑预留）
 * @param arg 未使用
 * @return NULL
 */
void *SD_HotPlugThread(void *arg);

/**
 * @brief 获取指定路径下的文件信息链表（按文件名时间戳升序）
 * @param path 目标目录绝对路径
 * @return 链表头指针；失败返回 NULL。返回的链表由模块持有，
 *         有效期为下一次 SD_GetFileList 调用或 SD_Destory 之前。
 */
SD_FileInfo_t *SD_GetFileList(const char *path);

/**
 * @brief 重新计算 SD 卡总容量/已用/剩余及百分比
 * @return SD_OK / 错误码
 */
int SD_CapacityCheck(void);

/**
 * @brief 获取容量信息
 * @param out_cap_info 输出缓冲，不可为 NULL
 * @return SD_OK / SD_ERR_PARAM / 错误码
 */
int SD_GetCapacity(SD_CapacityInfo_t *out_cap_info);

/**
 * @brief 主动释放 SD_GetFileList 返回的链表（可选调用）
 * @param head SD_GetFileList 返回的链表头
 * @note 若传入的正是模块当前持有的链表，内部会同步清空，
 *       之后 SD_Destory 不会重复释放。
 */
void SD_FreeFileList(SD_FileInfo_t *head);

#ifdef __cplusplus
}
#endif

#endif /* __SD_MODULE_H__ */
