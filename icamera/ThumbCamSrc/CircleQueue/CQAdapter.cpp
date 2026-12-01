#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <mutex>
#include "CQAdapter.h"
#include "CircleQueue.h"
#include "DataQueue.h"
#include "xrs_sdk.h"
#include "xrs_stream.h"

//! 对外适配层：屏蔽队列句柄管理，统一生产者写入与消费者取流入口

namespace
{

// 主队列参数（模块内部指定，外部无需传入）
//!\brief 缓冲区容量上限（字节），需覆盖 码率 x 预录时长
const int32_t CQ_QUEUE_MAX_SIZE = 6 * 1024 * 1024; // 6MB
//!\brief 缓冲区最长保留时长（秒），超时的数据在写入时被淘汰
const int32_t CQ_QUEUE_MAX_DURATION = 10;

//!\brief 适配层全局状态
struct AdapterState
{
    std::mutex mtx;
    bool bInited;                 // 是否已初始化
    CQ_HANDLE hQueue;             // 码流队列（音视频混排）
    std::vector<CQ_USER> vecUser; // 已注册的消费者

    AdapterState() : bInited(false), hQueue(CQ_INVALID_HANDLE)
    {
    }
};

AdapterState g_stAdapter;

//!\brief 内部错误码转换为对外错误码
int32_t MapError(int32_t s32Err)
{
    switch (s32Err)
    {
    case XRS_CQ_OK:
        return CQ_ADAPTER_OK;
    case XRS_CQ_ERR_INVALID_HANDLE:
    case XRS_CQ_ERR_INVALID_USER:
    case XRS_CQ_ERR_INVALID_PARAM:
        return CQ_ADAPTER_ERR_PARAM;
    case XRS_CQ_ERR_TOOMUCH_USER:
        return CQ_ADAPTER_ERR_TOO_MANY_USER;
    case XRS_CQ_ERR_BUSY:
    case XRS_CQ_ERR_USER_BUSY:
        return CQ_ADAPTER_ERR_BUSY;
    case XRS_CQ_ERR_EMPTY:
        return CQ_ADAPTER_ERR_NO_DATA;
    case XRS_CQ_ERR_TAIL:
        return CQ_ADAPTER_ERR_TAIL;
    case XRS_CQ_ERR_NO_IDR:
        return CQ_ADAPTER_ERR_NO_IDR;
    case XRS_CQ_ERR_OOM:
        return CQ_ADAPTER_ERR_NO_SPACE;
    default:
        return CQ_ADAPTER_ERR_INTERNAL;
    }
}

//!\brief 判断消费者句柄是否有效
bool IsValidUser(CQ_USER hUser)
{
    return (0 != hUser) && (XRS_CQ_ERR_INVALID_HANDLE != (uint32_t)hUser) &&
           (XRS_CQ_ERR_TOOMUCH_USER != (uint32_t)hUser);
}

//!\brief 判断帧类型是否为I帧（视频关键帧）
bool IsIFrameType(int32_t s32FrameType)
{
    switch (s32FrameType)
    {
    case PktIFrames:
    case PktQCIFIFrames:
    case PktSQCIFIFrames:
    case PktFourthIFrames:
    case PktCaptureIFrames:
    case PktIFramesForS1:
    case PktQCIFIFramesForS1:
    case PktFourthIFramesForS1:
    case PktIFramesForS2:
    case PktQCIFIFramesForS2:
    case PktFourthIFramesForS2:
    case PktIFramesForS3:
    case PktQCIFIFramesForS3:
    case PktFourthIFramesForS3:
        return true;
    default:
        return false;
    }
}

//!\brief 写入一帧，内部强制拷贝入队，调用方始终保留原缓冲区所有权
int32_t WriteFrame(int32_t s32Channel, int32_t s32Stream, int32_t s32FrameType, const uint8_t *pData,
                   int32_t s32DataSize, int64_t s64Timestamp)
{
    if (nullptr == pData || s32DataSize <= 0)
    {
        return CQ_ADAPTER_ERR_PARAM;
    }
    if (CQ_INVALID_HANDLE == g_stAdapter.hQueue)
    {
        // 队列不可用，缓冲区所有权始终属于调用方，此处不释放
        return CQ_ADAPTER_ERR_NOT_INIT;
    }

    CQ_DATA_S stData;
    memset(&stData, 0, sizeof(stData));
    stData.s32Channel = s32Channel;
    stData.s32Stream = s32Stream;
    stData.s32FrameType = s32FrameType;
    // 队列以 COPY 模式持有数据副本，此处去掉 const 限定仅用于填充入参
    stData.pData = const_cast<uint8_t *>(pData);
    stData.s32DataSize = s32DataSize;
    stData.s64Timestamp = s64Timestamp;

    int32_t s32Ret = CircleQueue_AddData(g_stAdapter.hQueue, &stData);
    // 队列内部已拷贝副本，无论成败都不接管也不释放调用方的缓冲区
    return MapError(s32Ret);
}

} // namespace

/* ===================== xrssdk -> CircleQueue 生产者桥接 =====================
 * xrssdk 组好 28 字节帧头后, 通过本回调把整帧写入循环缓冲区(录像消费端再取走)。
 * xrssdk 的码流索引(XRS_STREAM_*)、帧类型(XRS_FRAME_TYPE_*)与 CQAdapter 的
 * CQ_ADAPTER_STREAM_* / CQ_FRAME_TYPE_* 数值一一对齐, 可直接透传。 */
static int32_t xrs_frame_to_cq(const uint8_t *pData, int32_t s32Len, int32_t s32Stream, int32_t s32FrameType,
                               int64_t s64Timestamp, void *pUser)
{
    (void)pUser;
    if (CQ_ADAPTER_OK != CQAdapter_AddFrame(0, s32Stream, s32FrameType, pData, s32Len, s64Timestamp))
    {
        /* 写入失败(缓冲满/未初始化): 丢弃本帧, 不影响后续帧 */
        return -1;
    }
    return 0;
}

int32_t CQAdapter_Init(void)
{
    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (g_stAdapter.bInited)
    {
        return CQ_ADAPTER_OK;
    }

    CQ_PARAM_S stCQParam;
    memset(&stCQParam, 0, sizeof(stCQParam));
    stCQParam.s32MaxSize = CQ_QUEUE_MAX_SIZE;
    stCQParam.s32MaxDuration = CQ_QUEUE_MAX_DURATION;
    // 强制拷贝：队列内部自行分配并持有一份副本，绝不持有/释放生产者的缓冲区
    stCQParam.enMode = CQ_MODE_COPY;

    CQ_HANDLE hQueue = CircleQueue_Create(&stCQParam);
    if (CQ_INVALID_HANDLE == hQueue)
    {
        return CQ_ADAPTER_ERR_CREATE;
    }

    g_stAdapter.hQueue = hQueue;
    g_stAdapter.vecUser.clear();
    g_stAdapter.bInited = true;

    Xrs_Stream_RegisterSink(xrs_frame_to_cq, NULL);

    return CQ_ADAPTER_OK;
}

int32_t CQAdapter_DeInit(void)
{
    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        return CQ_ADAPTER_OK;
    }

    int32_t s32Ret = CQ_ADAPTER_OK;

    // 先释放并注销所有消费者，确保队列可销毁
    for (auto it = g_stAdapter.vecUser.begin(); it != g_stAdapter.vecUser.end(); it++)
    {
        CircleQueue_FlushUser(*it);
        int32_t s32UserRet = CircleQueue_DeleteUser(*it);
        if (CQ_ADAPTER_OK != MapError(s32UserRet))
        {
            s32Ret = MapError(s32UserRet);
        }
    }
    g_stAdapter.vecUser.clear();

    if (CQ_INVALID_HANDLE != g_stAdapter.hQueue)
    {
        int32_t s32QueueRet = CircleQueue_Destroy(g_stAdapter.hQueue);
        if (XRS_CQ_OK != s32QueueRet)
        {
            s32Ret = MapError(s32QueueRet);
        }
        g_stAdapter.hQueue = CQ_INVALID_HANDLE;
    }

    g_stAdapter.bInited = false;
    return s32Ret;
}

int32_t CQAdapter_IsInited(void)
{
    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    return g_stAdapter.bInited ? 1 : 0;
}

int32_t CQAdapter_AddFrame(int32_t s32Channel, int32_t s32Stream, int32_t s32FrameType, const uint8_t *pData,
                           int32_t s32DataSize, int64_t s64Timestamp)
{
    if (nullptr == pData || s32DataSize <= 0)
    {
        return CQ_ADAPTER_ERR_PARAM;
    }

    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        // 缓冲区所有权始终属于调用方，此处不释放
        return CQ_ADAPTER_ERR_NOT_INIT;
    }

    return WriteFrame(s32Channel, s32Stream, s32FrameType, pData, s32DataSize, s64Timestamp);
}

int32_t CQAdapter_AddUserEx(int32_t s32Channel, int32_t s32Stream, CQ_ADAPTER_START_E enStartPolicy,
                            int32_t s32StartOffsetMs, CQ_ADAPTER_USER *phUser)
{
    if (nullptr == phUser)
    {
        return CQ_ADAPTER_ERR_PARAM;
    }
    *phUser = 0;

    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        return CQ_ADAPTER_ERR_NOT_INIT;
    }

    CQ_USER_PARAM_EX_S stUserParam;
    memset(&stUserParam, 0, sizeof(stUserParam));
    stUserParam.stBase.s32Channel = s32Channel;
    stUserParam.stBase.s32Stream = s32Stream;
    stUserParam.enStartPolicy = (CQ_START_POLICY_E)enStartPolicy;
    stUserParam.s32StartOffsetMs = s32StartOffsetMs;

    CQ_USER hUser = CircleQueue_AddUserEx(g_stAdapter.hQueue, &stUserParam);
    if (!IsValidUser(hUser))
    {
        return (XRS_CQ_ERR_TOOMUCH_USER == (uint32_t)hUser) ? CQ_ADAPTER_ERR_TOO_MANY_USER : CQ_ADAPTER_ERR_INTERNAL;
    }

    g_stAdapter.vecUser.push_back(hUser);
    *phUser = hUser;
    return CQ_ADAPTER_OK;
}

int32_t CQAdapter_DeleteUser(CQ_ADAPTER_USER hUser)
{
    if (!IsValidUser(hUser))
    {
        return CQ_ADAPTER_ERR_PARAM;
    }

    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        return CQ_ADAPTER_ERR_NOT_INIT;
    }

    int32_t s32Ret = CircleQueue_DeleteUser(hUser);
    if (XRS_CQ_OK == s32Ret)
    {
        for (auto it = g_stAdapter.vecUser.begin(); it != g_stAdapter.vecUser.end(); it++)
        {
            if (*it == hUser)
            {
                g_stAdapter.vecUser.erase(it);
                break;
            }
        }
    }
    return MapError(s32Ret);
}

int32_t CQAdapter_GetData(CQ_ADAPTER_USER hUser, CQ_ADAPTER_FRAME_S *pstFrame)
{
    if (!IsValidUser(hUser) || nullptr == pstFrame)
    {
        return CQ_ADAPTER_ERR_PARAM;
    }
    memset(pstFrame, 0, sizeof(CQ_ADAPTER_FRAME_S));

    CQ_DATA_S stData;
    memset(&stData, 0, sizeof(stData));
    int32_t s32Ret = CircleQueue_GetData(hUser, &stData);
    if (XRS_CQ_OK != s32Ret)
    {
        return MapError(s32Ret);
    }

    pstFrame->pData = stData.pData;
    pstFrame->s32DataSize = stData.s32DataSize;
    pstFrame->s32FrameType = stData.s32FrameType;
    pstFrame->s32Channel = stData.s32Channel;
    pstFrame->s32Stream = stData.s32Stream;
    pstFrame->s64Timestamp = stData.s64Timestamp;
    pstFrame->s32Seq = stData.s32Seq;
    return CQ_ADAPTER_OK;
}

int32_t CQAdapter_ReleaseData(CQ_ADAPTER_USER hUser)
{
    if (!IsValidUser(hUser))
    {
        return CQ_ADAPTER_ERR_PARAM;
    }
    return MapError(CircleQueue_ReleaseData(hUser, nullptr));
}

int32_t CQAdapter_IsIFrame(int32_t s32FrameType)
{
    return IsIFrameType(s32FrameType) ? 1 : 0;
}

int32_t CQAdapter_Clear(void)
{
    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        return CQ_ADAPTER_ERR_NOT_INIT;
    }
    return MapError(CircleQueue_Clear(g_stAdapter.hQueue));
}

int32_t CQAdapter_GetStatus(CQ_ADAPTER_STATUS_S *pstStatus)
{
    if (nullptr == pstStatus)
    {
        return CQ_ADAPTER_ERR_PARAM;
    }
    memset(pstStatus, 0, sizeof(CQ_ADAPTER_STATUS_S));

    std::lock_guard<std::mutex> lock(g_stAdapter.mtx);
    if (!g_stAdapter.bInited)
    {
        return CQ_ADAPTER_ERR_NOT_INIT;
    }

    CQ_STATUS_S stStatus;
    memset(&stStatus, 0, sizeof(stStatus));
    int32_t s32Ret = CircleQueue_GetStatus(g_stAdapter.hQueue, &stStatus);
    if (XRS_CQ_OK != s32Ret)
    {
        return MapError(s32Ret);
    }

    pstStatus->s32UsedSpace = stStatus.s32UsedSpace;
    pstStatus->s32TotalSpace = stStatus.s32TotalSpace;
    pstStatus->s32NodeCount = stStatus.s32NodeCount;
    pstStatus->s32BufferedMs = stStatus.s32BufferedMs;
    pstStatus->s32HasIdr = stStatus.s32HasIdr;
    return CQ_ADAPTER_OK;
}
