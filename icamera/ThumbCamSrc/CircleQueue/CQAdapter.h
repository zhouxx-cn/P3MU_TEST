#ifndef __XRS_CQ_ADAPTER_H_
#define __XRS_CQ_ADAPTER_H_

/*!
 * \file CQAdapter.h
 * \brief 循环缓冲区对外适配层（生产者/消费者对接接口）
 *
 * 该文件是 CircleQueue 模块对外的统一入口，屏蔽队列句柄的创建与销毁，
 * 对生产者（venc/audin 写入码流）和消费者（录像/预览取流）提供简洁接口。
 * 模块只维护**一个**码流缓冲区（音视频混排），不做 MJPEG 通道区分。
 *
 * 典型使用流程：
 * \code
 *   // 系统启动
 *   CQAdapter_Init();
 *
 *   // 生产者（venc/audin 回调），模块内唯一的写入入口
 *   CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I,
 *                      pBuf, nBufLen, CQAdapter_MakeTimestamp(tSec, tUsec));
 *
 *   // 消费者（录像开始，普通录像）
 *   CQ_ADAPTER_USER hUser = 0;
 *   CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_MAIN,
 *                       CQ_ADAPTER_START_LATEST_IDR, 0, &hUser);
 *   while (recording) {
 *       CQ_ADAPTER_FRAME_S stFrame;
 *       if (CQAdapter_GetData(hUser, &stFrame) == CQ_ADAPTER_OK) {
 *           // stFrame.pData 指向队列内数据，用完必须调 CQAdapter_ReleaseData
 *           CQAdapter_ReleaseData(hUser);
 *       }
 *   }
 *   CQAdapter_DeleteUser(hUser);
 *
 *   // 系统退出
 *   CQAdapter_DeInit();
 * \endcode
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* 码流索引：模块内只有一个音视频混排队列，用索引区分音视频 */
#define CQ_ADAPTER_STREAM_ALL (0xff)/* 无过滤 */
#define CQ_ADAPTER_STREAM_MAIN (0)  /* 主码流（视频） */
#define CQ_ADAPTER_STREAM_AUDIO (1) /* 音频 */

/* 帧类型：取值与模块内部 FrameType_t 保持一致，不可修改 */
#define CQ_FRAME_TYPE_ERROR (0x00)
#define CQ_FRAME_TYPE_MAIN_I (0x01) /* 主码流 I 帧（含 SPS/PPS/VPS） */
#define CQ_FRAME_TYPE_MAIN_P (0x02) /* 主码流 P 帧 */
#define CQ_FRAME_TYPE_AUDIO (0x08)  /* 音频帧 */

/* 返回码 */
#define CQ_ADAPTER_OK (0)                  /* 成功 */
#define CQ_ADAPTER_ERR_PARAM (-1)          /* 参数错误 */
#define CQ_ADAPTER_ERR_NOT_INIT (-2)       /* 模块未初始化 */
#define CQ_ADAPTER_ERR_CREATE (-3)         /* 队列创建失败 */
#define CQ_ADAPTER_ERR_BUSY (-4)           /* 队列繁忙 */
#define CQ_ADAPTER_ERR_NO_DATA (-5)        /* 缓冲区无数据 */
#define CQ_ADAPTER_ERR_NO_IDR (-6)         /* 缓冲区内未找到I帧 */
#define CQ_ADAPTER_ERR_TAIL (-7)           /* 已读到缓冲区结尾 */
#define CQ_ADAPTER_ERR_NO_SPACE (-8)       /* 内存不足 */
#define CQ_ADAPTER_ERR_INTERNAL (-9)       /* 内部错误 */
#define CQ_ADAPTER_ERR_TOO_MANY_USER (-10) /* 消费者数量达上限 */

/* 通道/码流通配值，表示不过滤 */
#define CQ_ADAPTER_ALL_CHANNEL (0xff)
#define CQ_ADAPTER_ALL_STREAM (0xff)

/*!\brief 消费者首次取流的起始策略 */
typedef enum
{
    /* 从最新一帧开始取流（预览场景） */
    CQ_ADAPTER_START_NEWEST = 0,
    /* 从缓冲区中最近的一个I帧开始取流（普通录像） */
    CQ_ADAPTER_START_LATEST_IDR,
    /* 从[当前时刻 - 预录时长]之前的最近一个I帧开始取流（预录制场景） */
    CQ_ADAPTER_START_IDR_BEFORE_OFFSET,
} CQ_ADAPTER_START_E;

/*!\brief 消费者取到的一帧数据 */
typedef struct xrsCQ_ADAPTER_FRAME_S
{
    /*!\brief 数据地址，内存由队列持有，取用期间禁止释放 */
    uint8_t *pData;
    /*!\brief 数据长度（字节） */
    int32_t s32DataSize;
    /*!\brief 帧类型，取值同 SDK 的 FrameType_t */
    int32_t s32FrameType;
    /*!\brief 通道号 */
    int32_t s32Channel;
    /*!\brief 码流索引 */
    int32_t s32Stream;
    /*!\brief 时间戳，unix时间戳微秒数 */
    int64_t s64Timestamp;
    /*!\brief 帧序号，单调递增 */
    int32_t s32Seq;
} CQ_ADAPTER_FRAME_S;

/*!\brief 缓冲区状态 */
typedef struct xrsCQ_ADAPTER_STATUS_S
{
    /*!\brief 当前已占用内存（字节） */
    int32_t s32UsedSpace;
    /*!\brief 缓冲区总容量（字节） */
    int32_t s32TotalSpace;
    /*!\brief 当前有效帧数 */
    int32_t s32NodeCount;
    /*!\brief 缓冲区覆盖的时间长度（毫秒） */
    int32_t s32BufferedMs;
    /*!\brief 缓冲区中是否存在I帧 */
    int32_t s32HasIdr;
} CQ_ADAPTER_STATUS_S;

/*!\brief 消费者句柄 */
typedef uint32_t CQ_ADAPTER_USER;

/*!
*  @brief 初始化循环缓冲区模块
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 缓冲区容量、保留时长等参数在 CQAdapter.cpp 内部指定，无需外部传入；
*        重复调用返回CQ_ADAPTER_OK
*/
int32_t CQAdapter_Init(void);

/*!
*  @brief 反初始化循环缓冲区模块
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 会强制释放所有消费者并销毁队列，调用前需确保生产者已停止写入
*/
int32_t CQAdapter_DeInit(void);

/*!
*  @brief 查询模块是否已初始化
*  @return 1已初始化，0未初始化
*/
int32_t CQAdapter_IsInited(void);

/*!
*  @brief 生产者写入一帧数据（模块对外唯一的写入入口，内部强制拷贝）
*  @param s32Channel 通道号
*  @param s32Stream  码流索引，见 CQ_ADAPTER_STREAM_MAIN / CQ_ADAPTER_STREAM_AUDIO
*  @param s32FrameType 帧类型，见 CQ_FRAME_TYPE_*
*  @param pData     数据地址（只读）
*  @param s32DataSize 数据长度（字节）
*  @param s64Timestamp 时间戳，unix时间戳微秒数
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 本层内部强制拷贝一份数据入队，调用方始终保留 pData 的所有权，
*        写入失败（含模块未初始化）时本层也不会释放 pData；
*        调用方可在本次调用返回后立即复用或释放该缓冲区
*/
int32_t CQAdapter_AddFrame(int32_t s32Channel, int32_t s32Stream, int32_t s32FrameType, const uint8_t *pData,
                           int32_t s32DataSize, int64_t s64Timestamp);

/*!
*  @brief 添加消费者（可指定首次取流的起始策略）
*  @param s32Channel 通道号，CQ_ADAPTER_ALL_CHANNEL表示所有通道
*  @param s32Stream  码流索引，CQ_ADAPTER_ALL_STREAM表示所有码流
*  @param enStartPolicy 起始策略，见 CQ_ADAPTER_START_E
*  @param s32StartOffsetMs 预录制回溯时长（毫秒），仅 CQ_ADAPTER_START_IDR_BEFORE_OFFSET 有效
*  @param phUser     输出参数，消费者句柄
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 预览场景使用 CQ_ADAPTER_START_NEWEST；
*        录像场景使用 CQ_ADAPTER_START_LATEST_IDR 或 CQ_ADAPTER_START_IDR_BEFORE_OFFSET
*/
int32_t CQAdapter_AddUserEx(int32_t s32Channel, int32_t s32Stream, CQ_ADAPTER_START_E enStartPolicy,
                            int32_t s32StartOffsetMs, CQ_ADAPTER_USER *phUser);

/*!
*  @brief 删除消费者
*  @param hUser 消费者句柄
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 删除前需确保已释放该消费者占用的帧，否则返回CQ_ADAPTER_ERR_BUSY
*/
int32_t CQAdapter_DeleteUser(CQ_ADAPTER_USER hUser);

/*!
*  @brief 消费者取一帧数据
*  @param hUser    消费者句柄
*  @param pstFrame 输出参数，帧数据
*  @return CQ_ADAPTER_OK成功，CQ_ADAPTER_ERR_NO_DATA/CQ_ADAPTER_ERR_TAIL表示暂无数据，其他为错误码
*  @note 取到的数据在使用期间必须通过 CQAdapter_ReleaseData 释放，否则节点无法回收
*/
int32_t CQAdapter_GetData(CQ_ADAPTER_USER hUser, CQ_ADAPTER_FRAME_S *pstFrame);

/*!
*  @brief 消费者释放一帧数据
*  @param hUser 消费者句柄
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 必须与 CQAdapter_GetData 成对调用
*/
int32_t CQAdapter_ReleaseData(CQ_ADAPTER_USER hUser);

/*!
*  @brief 判断帧类型是否为I帧（视频关键帧）
*  @param s32FrameType 帧类型
*  @return 1是I帧，0不是
*/
int32_t CQAdapter_IsIFrame(int32_t s32FrameType);

/*!
*  @brief 清空码流缓冲区（结束录像时调用，快速清空且不阻塞调用方）
*  @return CQ_ADAPTER_OK成功，其他为错误码
*  @note 序号不重置，老消费者在缓冲区重新有数据后自动切换到新数据流
*/
int32_t CQAdapter_Clear(void);

/*!
*  @brief 查询缓冲区状态
*  @param pstStatus 输出参数，状态信息
*  @return CQ_ADAPTER_OK成功，其他为错误码
*/
int32_t CQAdapter_GetStatus(CQ_ADAPTER_STATUS_S *pstStatus);

/*!
*  @brief 由秒和微秒生成unix时间戳微秒数
*  @param dwSec 秒
*  @param dwUsec 微秒
*  @return unix时间戳微秒数
*  @note 头内内联实现，不占用动态库导出符号
*/
static inline int64_t CQAdapter_MakeTimestamp(uint32_t dwSec, uint32_t dwUsec)
{
    return (int64_t)dwSec * 1000000 + (int64_t)dwUsec;
}

#ifdef __cplusplus
}
#endif

#endif
