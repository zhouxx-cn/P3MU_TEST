/**
 * @file    Player.c
 * @brief   录像回放模块实现
 *
 * 设计要点：
 *   1. 接口优先级：Init > Creat > Start，Uninit > Destory > Stop。
 *      高优先级接口只做“状态标志 + 信号量唤醒”，不等待低优先级业务，
 *      避免被 Pop 线程、Start/Stop 控制的变量阻塞。
 *   2. pop 线程采用“信号量整体阻塞 + 全局状态双重判断”：
 *        - sem_wait 负责线程整体挂起；
 *        - g_player_created / g_player_running 负责业务启停；
 *        - g_player_skip_once 控制线程直接 continue 跳过本轮。
 *   3. 回放倍速：每个 40ms 周期内连续读取 multiple 帧，只把最后一帧抛给 UI，
 *      从而在不改变基础延时的前提下实现 2x/4x/8x 快放。
 *   4. 文件链表由 SD 模块生成，本模块仅保存指针，仅在 Uninit/Destory 释放。
 */

#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE          /* 暴露 usleep 等 POSIX/GNU 接口 */
#endif

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>

#include "Player.h"

#define PLAYER_POP_INTERVAL_US   40000   /* pop 线程基础延时：40ms */
#define PLAYER_MAX_MULTIPLE      8       /* 最大回放倍数 */
#define PLAYER_PATH_MAX          512     /* 文件路径最大长度 */

/* ------------------------------------------------------------------------- */
/* 全局状态                                                                  */
/* ------------------------------------------------------------------------- */

/* 生命周期状态锁：只保护标志位与倍数，临界区必须极短 */
static pthread_mutex_t g_player_lock = PTHREAD_MUTEX_INITIALIZER;

/* 回放句柄锁：保护 MP4PopHandle 与当前文件路径，避免 Set/Read 竞争 */
static pthread_mutex_t g_pop_lock = PTHREAD_MUTEX_INITIALIZER;

/* pop 线程整体阻塞信号量 */
static sem_t           g_pop_sem;
static int             g_sem_inited     = 0;

static pthread_t       g_pop_tid;
static int             g_thread_created = 0;   /* 线程是否已创建 */
static int             g_thread_exit    = 0;   /* 线程退出标志 */

static int             g_player_inited  = 0;   /* Player_Init 是否完成 */
static int             g_player_created = 0;   /* Player_Creat 是否完成 */
static int             g_player_running = 0;   /* Player_Start/Stop 控制 */
static int             g_player_multiple = 1;  /* 回放倍数 */
static int             g_player_skip_once = 0; /* 1=下一轮直接 continue */

/* 当前回放文件路径（由 Player_SetPlayerVideo 重置） */
static char            g_player_file_path[PLAYER_PATH_MAX] = {0};

/* MP4 逐帧回放句柄 */
static MP4PopHandle    g_pop_handle;
static int             g_pop_handle_inited = 0;
static int             g_need_seek = 1;        /* 下一次取帧前是否需要 seek */

/* SD 模块返回的录像文件链表（仅 Uninit/Destory 释放） */
static SD_FileInfo_t  *g_video_list = NULL;

/* UI 层注册的推流回调；NULL 表示使用默认 UI_Playerstream */
static PlayerStreamCallback_t g_ui_stream_cb = NULL;

/* ------------------------------------------------------------------------- */
/* UI 回调弱符号兜底实现                                                     */
/* ------------------------------------------------------------------------- */

__attribute__((weak)) int UI_Playerstream(PlayerFrame_t *p_frame)
{
    (void)p_frame;
    return 0;
}

/* ------------------------------------------------------------------------- */
/* 生命周期接口                                                              */
/* ------------------------------------------------------------------------- */

/*
 * Player_Init：创建模块实例、初始化内部数据、启动 pop 线程。
 * 线程创建后立即阻塞在信号量上，等待 Creat/Start 唤醒。
 */
int Player_Init(void)
{
    int ret = 0;
	printf("[CYADD] Player_init======0=====\n");

    pthread_mutex_lock(&g_player_lock);

    if (g_player_inited)
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_OK;
    }
	printf("[CYADD] Player_init======1=====\n");

    /* 全量初始化内部数据 */
    memset(&g_pop_handle, 0, sizeof(g_pop_handle));
    g_pop_handle_inited = 0;
    g_need_seek         = 1;
    g_player_created    = 0;
    g_player_running    = 0;
    g_player_skip_once  = 0;
    g_player_multiple   = 1;
    g_thread_exit       = 0;
    g_player_file_path[0] = '\0';
    g_video_list        = NULL;
	printf("[CYADD] Player_init======2=====\n");

    if (0 != sem_init(&g_pop_sem, 0, 0))
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_ERR_THREAD;
    }
    g_sem_inited = 1;
	printf("[CYADD] Player_init======3=====\n");

    ret = pthread_create(&g_pop_tid, NULL, Player_PopstreamThead, NULL);
    if (0 != ret)
    {
        (void)sem_destroy(&g_pop_sem);
        g_sem_inited = 0;
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_ERR_THREAD;
    }
	printf("[CYADD] Player_init======4=====\n");

    g_thread_created = 1;
    g_player_inited  = 1;

    pthread_mutex_unlock(&g_player_lock);
	printf("[CYADD] Player_init======5=====\n");

    return PLAYER_OK;
}

/*
 * Player_Uninit：停止 pop 线程并回收全部资源。
 * 关键：先置退出标志并 post 信号量唤醒线程，再 join，确保线程完全退出。
 */
int Player_Uninit(void)
{
    int created = 0;
    int inited  = 0;
    SD_FileInfo_t *list = NULL;

    pthread_mutex_lock(&g_player_lock);
    inited  = g_player_inited;
    created = g_thread_created;
    g_thread_exit    = 1;
    g_player_running = 0;
    g_player_created = 0;
    pthread_mutex_unlock(&g_player_lock);

    if (!inited)
    {
        return PLAYER_OK;
    }

    /* 唤醒可能阻塞在信号量上的 pop 线程 */
    if (g_sem_inited)
    {
        (void)sem_post(&g_pop_sem);
    }

    if (created)
    {
        (void)pthread_join(g_pop_tid, NULL);
    }

    /* 释放 SD 文件链表（仅 Uninit/Destory 允许释放） */
    pthread_mutex_lock(&g_player_lock);
    list = g_video_list;
    g_video_list = NULL;
    pthread_mutex_unlock(&g_player_lock);

    if (NULL != list)
    {
        SD_FreeFileList(list);
    }

    /* 释放回放句柄及内部 MP4 缓存 */
    pthread_mutex_lock(&g_pop_lock);
    if (g_pop_handle_inited)
    {
        MP4PopHandle_Close(&g_pop_handle);
        g_pop_handle_inited = 0;
    }
    memset(&g_pop_handle, 0, sizeof(g_pop_handle));
    g_need_seek = 1;
    pthread_mutex_unlock(&g_pop_lock);

    pthread_mutex_lock(&g_player_lock);
    if (g_sem_inited)
    {
        (void)sem_destroy(&g_pop_sem);
        g_sem_inited = 0;
    }
    g_thread_created  = 0;
    g_thread_exit     = 0;
    g_player_inited   = 0;
    g_player_file_path[0] = '\0';
    pthread_mutex_unlock(&g_player_lock);

    return PLAYER_OK;
}

/*
 * Player_Creat：新建播放器实例。
 * 初始化回放句柄（回放缓存资源）并 post 信号量唤醒 pop 线程。
 */
int Player_Creat(void)
{
	printf("[CYADD] Player_Creat======0=====\n");
    pthread_mutex_lock(&g_player_lock);
    if (!g_player_inited)
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_ERR_STATE;
    }printf("[CYADD] Player_Creat======1=====\n");
    if (g_player_created)
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_OK;
    }printf("[CYADD] Player_Creat======2=====\n");
    pthread_mutex_unlock(&g_player_lock);

    /* 初始化回放句柄（内部回放缓存由 MP4Player 在首次打开文件时申请） */
    pthread_mutex_lock(&g_pop_lock);printf("[CYADD] Player_Creat======3=====\n");
    if (0 != MP4PopHandle_Init(&g_pop_handle, g_player_file_path, 0, 0))
    {
        pthread_mutex_unlock(&g_pop_lock);
        return PLAYER_ERR_IO;
    }printf("[CYADD] Player_Creat======4=====\n");
    g_pop_handle_inited = 1;
    g_need_seek = 1;
    pthread_mutex_unlock(&g_pop_lock);
	printf("[CYADD] Player_Creat======5=====\n");

    pthread_mutex_lock(&g_player_lock);
    g_player_created   = 1;
    g_player_running   = 0;
    g_player_skip_once = 0;
    pthread_mutex_unlock(&g_player_lock);
	printf("[CYADD] Player_Creat======6=====\n");

    /* 唤醒 pop 线程，使其进入可运行状态 */
    if (g_sem_inited)
    {
        (void)sem_post(&g_pop_sem);
    }
	printf("[CYADD] Player_Creat======7=====\n");

    return PLAYER_OK;
}

/*
 * Player_Destory：销毁播放器实例。
 * 释放回放缓存，并让 pop 线程回到信号量阻塞状态；不停止线程本身。
 */
int Player_Destory(void)
{
    SD_FileInfo_t *list = NULL;

    pthread_mutex_lock(&g_player_lock);
    if (!g_player_inited)
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_OK;
    }
    g_player_running = 0;
    g_player_created = 0;
    pthread_mutex_unlock(&g_player_lock);

    /* 唤醒线程，使其尽快回到整体阻塞点 */
    if (g_sem_inited)
    {
        (void)sem_post(&g_pop_sem);
    }

    /* 释放回放句柄与内部 MP4 缓存 */
    pthread_mutex_lock(&g_pop_lock);
    if (g_pop_handle_inited)
    {
        MP4PopHandle_Close(&g_pop_handle);
        g_pop_handle_inited = 0;
    }
    memset(&g_pop_handle, 0, sizeof(g_pop_handle));
    g_need_seek = 1;
    pthread_mutex_unlock(&g_pop_lock);

    /* 释放文件链表（Destory 允许释放） */
    pthread_mutex_lock(&g_player_lock);
    list = g_video_list;
    g_video_list = NULL;
    g_player_skip_once = 0;
    pthread_mutex_unlock(&g_player_lock);

    if (NULL != list)
    {
        SD_FreeFileList(list);
    }

    return PLAYER_OK;
}

/*
 * Player_Start：通知 pop 线程开始读帧/抛帧。
 * 只修改状态变量并唤醒线程，不阻塞等待业务执行。
 */
int Player_Start(void)
{
    int was_running = 0;
	printf("[CYADD] Player_Creat======8=====\n");

    pthread_mutex_lock(&g_player_lock);
    if (!g_player_inited || !g_player_created)
    {
        pthread_mutex_unlock(&g_player_lock);
        return PLAYER_ERR_STATE;
    }
    was_running        = g_player_running;
    g_player_running   = 1;
    g_player_skip_once = 0;
    pthread_mutex_unlock(&g_player_lock);
	printf("[CYADD] Player_Creat======9=====\n");

    /* 只在 0->1 的启动沿 post 一次，避免重复 Start 累积信号量计数，
     * 否则 Stop 后线程会带着残留计数空转。 */
    if ((!was_running) && g_sem_inited)
    {
        (void)sem_post(&g_pop_sem);
    }
	printf("[CYADD] Player_Creat======10=====\n");

    return PLAYER_OK;
}

/*
 * Player_Stop：通知 pop 线程暂停读帧/抛帧。
 * 严格不执行任何反初始化与资源释放操作。
 */
int Player_Stop(void)
{
    pthread_mutex_lock(&g_player_lock);
    g_player_running = 0;
    pthread_mutex_unlock(&g_player_lock);

    return PLAYER_OK;
}

/* ------------------------------------------------------------------------- */
/* 业务接口                                                                  */
/* ------------------------------------------------------------------------- */

/*
 * Player_GetVideoList：从 SD 模块获取录像文件链表，并更新内部保存指针。
 * 注意：该指针仅允许在 Player_Uninit / Player_Destory 中释放。
 */
SD_FileInfo_t *Player_GetVideoList(void)
{
    SD_FileInfo_t *list = SD_GetFileList(PLAYER_VIDEO_DIR);

    pthread_mutex_lock(&g_player_lock);
    g_video_list = list;   /* 每次调用必须更新保存指针 */
    pthread_mutex_unlock(&g_player_lock);

    return list;
}

/*
 * Player_SetPlayerVideo：立即重置 pop 线程使用的全局文件路径。
 */
int Player_SetPlayerVideo(const SD_FileInfo_t *p_file)
{
#if 0
    if ((NULL == p_file) || ('\0' == p_file->path[0]))
    {
        return PLAYER_ERR_PARAM;
    }
#endif
    pthread_mutex_lock(&g_pop_lock);
#if 0
    (void)snprintf(g_player_file_path, sizeof(g_player_file_path),
                   "%s", p_file->path);
#else
    (void)snprintf(g_player_file_path, sizeof(g_player_file_path),
                   "%s", "/tmp/app/disk/mmcblk0p1/video/20261126/rec_20261126_113426.mp4");
printf("[CYADD] g_player_file_path[%s]\n",g_player_file_path);
#endif
#if 0
    if (g_pop_handle_inited)
    {
        /* 关闭旧文件，释放上一路回放缓存；下一帧会重新打开新文件 */
        MP4PopHandle_Close(&g_pop_handle);
        (void)snprintf(g_pop_handle.szFilePath, sizeof(g_pop_handle.szFilePath),
                       "%s", p_file->path);
    }
#else
	printf("[CYADD] g_pop_handle_inited [%d] \n",g_pop_handle_inited);
    if (g_pop_handle_inited)
    {
        /* 关闭旧文件，释放上一路回放缓存；下一帧会重新打开新文件 */
        MP4PopHandle_Close(&g_pop_handle);
        (void)snprintf(g_pop_handle.szFilePath, sizeof(g_pop_handle.szFilePath),
                       "%s",  "/tmp/app/disk/mmcblk0p1/video/20261126/rec_20261126_113426.mp4");
    }

#endif
    g_need_seek = 1;

    pthread_mutex_unlock(&g_pop_lock);

    return PLAYER_OK;
}

/*
 * Player_SetStreamCallback：注册 UI 层推流回调。
 * 注册后 pop 线程统一通过 g_ui_stream_cb 推帧；
 * 传入 NULL 时恢复默认 UI_Playerstream。
 */
int Player_SetStreamCallback(PlayerStreamCallback_t callback)
{
    pthread_mutex_lock(&g_player_lock);
    g_ui_stream_cb = callback;
    pthread_mutex_unlock(&g_player_lock);

    return PLAYER_OK;
}

/*
 * Player_SetMultiple：修改回放倍数全局变量。
 */
int Player_SetMultiple(int multiple)
{
    if (multiple < 1)
    {
        multiple = 1;
    }
    if (multiple > PLAYER_MAX_MULTIPLE)
    {
        multiple = PLAYER_MAX_MULTIPLE;
    }

    pthread_mutex_lock(&g_player_lock);
    g_player_multiple = multiple;
    pthread_mutex_unlock(&g_player_lock);

    return PLAYER_OK;
}

/*
 * Player_PopOneFrame：从当前录像文件读取一帧并输出。
 *
 * 倍速逻辑：一个 40ms 周期内连续读取 multiple 帧，只返回最后一帧，
 * 从而把“读帧速率”提升为 multiple 倍，基础延时保持不变。
 */
int Player_PopOneFrame(PlayerFrame_t *p_frame, const char *file_path)
{
    int multiple = 1;
    int i        = 0;
    int got      = 0;
    int ret      = 0;

    if (NULL == p_frame)
    {
        return PLAYER_ERR_PARAM;
    }

    memset(p_frame, 0, sizeof(*p_frame));

    pthread_mutex_lock(&g_player_lock);
    multiple = g_player_multiple;
    pthread_mutex_unlock(&g_player_lock);

    if (multiple < 1)
    {
        multiple = 1;
    }
    if (multiple > PLAYER_MAX_MULTIPLE)
    {
        multiple = PLAYER_MAX_MULTIPLE;
    }

    pthread_mutex_lock(&g_pop_lock);

    if (!g_pop_handle_inited)
    {
        pthread_mutex_unlock(&g_pop_lock);
        return PLAYER_ERR_STATE;
    }

    /* 全局文件路径与当前句柄路径不一致时，立即切换文件 */
    if ((NULL != file_path) && ('\0' != file_path[0]) &&
        (0 != strcmp(file_path, g_pop_handle.szFilePath)))
    {
        MP4PopHandle_Close(&g_pop_handle);
        (void)snprintf(g_pop_handle.szFilePath, sizeof(g_pop_handle.szFilePath),
                       "%s", file_path);
        g_need_seek = 1;
    }

    for (i = 0; i < multiple; i++)
    {
        char        *buf   = NULL;
        int          size  = 0;
        int          ftype = 0;
        int          key   = 0;
        unsigned int sec   = 0;
        unsigned int usec  = 0;
        int          need_time = 0;   /* 0=不依赖 start_time 定位 */

        ret = pop_one_frame_from_sector_MP4(&g_pop_handle, 0,
                                            &buf, &size, &ftype, &key,
                                            &sec, &usec, &g_need_seek,
                                            &need_time);
        if (0 != ret)
        {
            /* 已成功读到帧后遇到文件结束：保留上一帧，下一轮再报结束 */
            if ((1 == ret) && (got > 0))
            {
                ret = 0;
            }
            break;
        }

        p_frame->p_frame_buffer = buf;
        p_frame->size           = size;
        p_frame->frametype      = ftype;
        p_frame->keyframe       = key;
        p_frame->real_time_sec  = sec;
        p_frame->real_time_usec = usec;
        got++;
		printf("[CYADD] p_frame->size[%d] p_frame->frametype[%d] got[%d] \n",p_frame->size-1,p_frame->frametype,got);
    }

    pthread_mutex_unlock(&g_pop_lock);

    if (PLAYER_OK == ret)
    {
        return PLAYER_OK;
    }
    if ((1 == ret) || (2 == ret))
    {
        return ret;              /* 文件结束 / 文件不存在，交给上层处理 */
    }

    return PLAYER_ERR_IO;
}

/* ------------------------------------------------------------------------- */
/* pop 推帧线程                                                              */
/* ------------------------------------------------------------------------- */

/*
 * Player_PopstreamThead：无限循环推帧线程。
 *
 * 阻塞模型：
 *   - 外层 sem_wait 实现线程整体阻塞（Creat/Start/Destory/Uninit 负责唤醒）；
 *   - 内层 while 由 g_player_running 控制业务启停；
 *   - g_player_skip_once 为 1 时直接 continue 跳过本轮；
 *   - 每轮基础延时固定 40ms。
 */
void *Player_PopstreamThead(void *arg)
{
    (void)arg;

    for (;;)
    {
        int exit_flag = 0;
        int runnable  = 0;

        if (g_sem_inited)
        {
            (void)sem_wait(&g_pop_sem);
        }

        pthread_mutex_lock(&g_player_lock);
        exit_flag = g_thread_exit;
        runnable  = (g_player_created && g_player_running) ? 1 : 0;
        pthread_mutex_unlock(&g_player_lock);
		PlayerStreamCallback_t cb = NULL;
		
		/* 取 UI 层通过 Set 接口注册的回调*/
		pthread_mutex_lock(&g_player_lock);
		cb = g_ui_stream_cb;
		pthread_mutex_unlock(&g_player_lock);

        if (exit_flag)
        {
            break;
        }

        /*
         * Stop 后 running=0，但信号量可能仍残留历史 post（例如 Creat/Start
         * 与 Stop 紧邻调用）。若直接 continue 会无延时地反复唤醒、空转，
         * 导致 CPU 占用飙升。这里统一按基础周期节流，未处于运行态时
         * 最多 25 次/秒，随后回到 sem_wait 阻塞。
         */
        if (!runnable)
        {
            usleep(PLAYER_POP_INTERVAL_US);
            continue;
        }

        for (;;)
        {
            int  running  = 0;
            int  created  = 0;
            int  skip     = 0;
            char path[PLAYER_PATH_MAX];
            int  ret      = 0;
            PlayerFrame_t frame;

            pthread_mutex_lock(&g_player_lock);
            running  = g_player_running;
            created  = g_player_created;
            exit_flag = g_thread_exit;
            skip     = g_player_skip_once;
            if (skip)
            {
                g_player_skip_once = 0;
            }
            pthread_mutex_unlock(&g_player_lock);

            if (exit_flag || (!running) || (!created))
            {
                break;
            }

            /* 固定基础延时：40ms */
            usleep(PLAYER_POP_INTERVAL_US);

            if (skip)
            {
                /* 全局状态要求跳过本轮：不读帧、不推流 */
                continue;
            }

            pthread_mutex_lock(&g_pop_lock);
            (void)snprintf(path, sizeof(path), "%s", g_player_file_path);
            pthread_mutex_unlock(&g_pop_lock);

            memset(&frame, 0, sizeof(frame));
            ret = Player_PopOneFrame(&frame, path);
            if (PLAYER_OK == ret)
            {
				/*未注册则使用跳过 */
                if (NULL == cb)
                {
                	printf("[CYADD] cb == NULL!!!");
                    continue;
                }
				//if(frame.size != 321)
				{
					/*只推送视频帧，音频帧不推送ui*/
	                /* 推送给上层 UI（回调内帧缓冲有效） */
	                (void)cb(&frame);
				}

            }
            else if (1 == ret)
            {
                /* 文件读取完毕：自动暂停，等待上层切换文件后重新 Start */
                pthread_mutex_lock(&g_player_lock);
                g_player_running = 0;
                pthread_mutex_unlock(&g_player_lock);
                break;
            }
            else if (2 == ret)
            {
                /* 文件不存在：直接跳过本轮 */
                continue;
            }
            else
            {
                /* 读取/解封装错误：跳过本轮，不退出线程 */
                continue;
            }
        }
    }

    return NULL;
}
