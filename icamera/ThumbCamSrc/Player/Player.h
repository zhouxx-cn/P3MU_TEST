/**
 * @file    Player.h
 * @brief   录像回放模块（Player）对外接口定义
 *
 * 依赖：
 *   - SD 模块：SD_GetFileList() 获取录像文件链表
 *   - MP4 模块：pop_one_frame_from_sector_MP4() 逐帧解封装
 *
 * 接口优先级：Init > Creat > Start，Uninit > Destory > Stop
 */

#ifndef __PLAYER_MODULE_H__
#define __PLAYER_MODULE_H__

#include <stdint.h>

#include "../SD/SD.h"          /* SD_FileInfo_t */
#include "../mp4/include/mp4_player.h"  /* MP4PopHandle */

#ifdef __cplusplus
extern "C" {
#endif

/* 录像文件根目录（按产品实际挂载路径调整） */
#ifndef PLAYER_VIDEO_DIR
#define PLAYER_VIDEO_DIR    "/tmp/app/disk/mmcblk0p1/video"
#endif

/* 统一返回码 */
#define PLAYER_OK           (0)
#define PLAYER_ERR_PARAM    (-1)   /* 入参非法 */
#define PLAYER_ERR_STATE    (-2)   /* 状态不允许（未 Init/未 Creat） */
#define PLAYER_ERR_NOMEM    (-3)   /* 内存申请失败 */
#define PLAYER_ERR_THREAD   (-4)   /* 线程创建失败 */
#define PLAYER_ERR_IO       (-5)   /* 文件/解封装错误 */

/* 一次抛给 UI 的帧数据 */
typedef struct tagPlayerFrame
{
    char         *p_frame_buffer;   /* H.264 Annex-B 裸流（模块内部缓冲，回调内有效） */
    int           size;             /* 帧字节数 */
    int           frametype;        /* 帧类型：1=I 帧，2=P 帧，0x08=音频帧（跳过转码） */
    int           keyframe;         /* 是否关键帧：1=是，0=否 */
    unsigned int  real_time_sec;    /* 绝对时间：秒 */
    unsigned int  real_time_usec;   /* 绝对时间：微秒 */
} PlayerFrame_t;

/**
 * @brief UI 推流回调，由上层 UI 模块实现。
 *        模块内提供弱符号空实现，保证本模块可独立编译链接；
 *        上层定义同名强符号即可覆盖。
 */
int UI_Playerstream(PlayerFrame_t *p_frame);

/* UI 推流回调函数指针类型 */
typedef int (*PlayerStreamCallback_t)(PlayerFrame_t *p_frame);

/**
 * @brief 注册 UI 推流回调。
 *        调用后 pop 线程改为调用 callback；传入 NULL 时恢复默认
 *        UI_Playerstream（弱符号实现或上层强符号实现）。
 * @param callback UI 层提供的回调函数指针
 * @return PLAYER_OK
 */
int Player_SetStreamCallback(PlayerStreamCallback_t callback);

/* ------------------------------------------------------------------------- */
/* 生命周期接口                                                              */
/* ------------------------------------------------------------------------- */

/** 创建回放模块实例并启动 pop 推帧线程（线程初始阻塞等待 Creat/Start） */
int Player_Init(void);

/** 回收全部内存、安全停止并等待 pop 线程退出 */
int Player_Uninit(void);

/** 新建播放器实例：初始化回放缓存，信号量唤醒 pop 线程 */
int Player_Creat(void);

/** 销毁播放器实例：释放回放缓存，信号量暂停 pop 线程 */
int Player_Destory(void);

/** 通知 pop 线程开始读帧与抛帧 */
int Player_Start(void);

/** 通知 pop 线程暂停读帧与抛帧（不做任何资源释放） */
int Player_Stop(void);

/* ------------------------------------------------------------------------- */
/* 业务接口                                                                  */
/* ------------------------------------------------------------------------- */

/**
 * @brief 获取录像文件链表（来自 SD 模块），并保存到模块内部
 * @return 链表头指针；失败返回 NULL
 * @note 内部保存的指针仅在 Player_Uninit / Player_Destory 中释放
 */
SD_FileInfo_t *Player_GetVideoList(void);

/**
 * @brief 切换到指定录像文件，立即重置 pop 线程使用的全局文件路径
 * @param p_file 录像文件节点（使用其 path 字段）
 */
int Player_SetPlayerVideo(const SD_FileInfo_t *p_file);

/**
 * @brief 设置回放倍数（1=正常，2=2 倍速，...）
 * @param multiple 建议范围 1~8，小于 1 按 1 处理
 */
int Player_SetMultiple(int multiple);

/**
 * @brief 从当前录像文件读取一帧并输出
 * @param p_frame   帧数据输出
 * @param file_path 全局文件路径；非空且与当前路径不同时自动切换
 * @return PLAYER_OK=成功，1=文件结束，2=文件不存在，负值=错误
 */
int Player_PopOneFrame(PlayerFrame_t *p_frame, const char *file_path);

/**
 * @brief pop 推帧线程入口（内部无限循环，基础延时 40ms）
 */
void *Player_PopstreamThead(void *arg);

#ifdef __cplusplus
}
#endif

#endif /* __PLAYER_MODULE_H__ */
