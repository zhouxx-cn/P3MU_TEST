/*
 * CQAdapter 宿主功能用例（x86 + ASan/valgrind 验证内存安全）
 * 覆盖：强制COPY语义、单队列音视频混排、预录I帧定位、时长淘汰
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "CQAdapter.h"

static int g_fail = 0;
#define CHECK(cond, msg)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            printf("  [FAIL] %s (line %d)\n", msg, __LINE__);                                                          \
            g_fail++;                                                                                                  \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            printf("  [ok] %s\n", msg);                                                                                \
        }                                                                                                              \
    } while (0)

/* 造一帧带特征字节的数据 */
static uint8_t *make_buf(uint8_t tag, int32_t len)
{
    uint8_t *p = (uint8_t *)malloc(len);
    memset(p, tag, len);
    return p;
}

int main(void)
{
    printf("=== CQAdapter 功能用例 ===\n");

    /* ---------- 1. 生命周期 ---------- */
    printf("[1] 生命周期\n");
    CHECK(CQAdapter_IsInited() == 0, "初始未初始化");
    CHECK(CQAdapter_Init() == CQ_ADAPTER_OK, "Init 成功");
    CHECK(CQAdapter_IsInited() == 1, "Init 后已初始化");
    CHECK(CQAdapter_Init() == CQ_ADAPTER_OK, "重复 Init 幂等");

    /* ---------- 2. 未初始化时写入不崩、不释放调用方缓冲 ---------- */
    printf("[2] 参数与边界\n");
    {
        uint8_t *p = make_buf(0xAA, 128);
        CHECK(CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, p, 128, 1000) == CQ_ADAPTER_OK,
              "正常写入成功");
        /* 调用方缓冲仍可访问 => 未被适配层释放 */
        CHECK(p[0] == 0xAA && p[127] == 0xAA, "调用方缓冲区未被释放/篡改");
        free(p);

        CHECK(CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, NULL, 128, 1000) ==
                  CQ_ADAPTER_ERR_PARAM,
              "空指针被拒");
        CHECK(CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, p, 0, 1000) == CQ_ADAPTER_ERR_PARAM,
              "零长度被拒");
    }

    /* ---------- 3. 单队列音视频混排 + 消费者过滤 ---------- */
    printf("[3] 单队列音视频混排\n");
    {
        CQ_ADAPTER_USER hUser = 0;
        CHECK(CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_ALL_STREAM, CQ_ADAPTER_START_LATEST_IDR, 0,
                                  &hUser) == CQ_ADAPTER_OK,
              "添加消费者成功");
        CHECK(hUser != 0, "消费者句柄有效");

        /* 写入 1 个 I 帧 + 1 个 P 帧 + 1 个音频帧 + 1 个填充帧
           注：队列设计为消费者滞后生产者一个节点，最后一个节点本轮不可读，
           因此多写一帧填充，才能把前面的音频帧读出来 */
        uint8_t *pI = make_buf(0x11, 1024);
        uint8_t *pP = make_buf(0x22, 2048);
        uint8_t *pA = make_buf(0x33, 256);
        uint8_t *pF = make_buf(0x44, 128);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, pI, 1024, 1000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, pP, 2048, 2000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_AUDIO, CQ_FRAME_TYPE_AUDIO, pA, 256, 3000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, pF, 128, 4000);
        free(pI);
        free(pP);
        free(pA);
        free(pF);

        /* 消费者应能取到 I/P/音频 3 帧（顺序为写入顺序） */
        CQ_ADAPTER_FRAME_S stFrame;
        int nGot = 0;
        int bGotI = 0, bGotP = 0, bGotA = 0;
        while (nGot < 3 && CQAdapter_GetData(hUser, &stFrame) == CQ_ADAPTER_OK)
        {
            if (stFrame.s32FrameType == CQ_FRAME_TYPE_MAIN_I)
            {
                bGotI = 1;
                CHECK(stFrame.s32DataSize == 1024, "I帧长度正确");
            }
            if (stFrame.s32FrameType == CQ_FRAME_TYPE_MAIN_P)
            {
                bGotP = 1;
                CHECK(stFrame.s32DataSize == 2048, "P帧长度正确");
            }
            if (stFrame.s32FrameType == CQ_FRAME_TYPE_AUDIO)
            {
                bGotA = 1;
                CHECK(stFrame.s32DataSize == 256, "音频帧长度正确");
            }
            CHECK(stFrame.pData != NULL, "帧数据非空");
            nGot++;
            CQAdapter_ReleaseData(hUser);
        }
        CHECK(nGot == 3, "取到 I/P/音频 共 3 帧（音视频同队列）");
        CHECK(bGotI && bGotP && bGotA, "I/P/音频帧类型均正确");

        CQAdapter_DeleteUser(hUser);
    }

    /* ---------- 4. 消费者按码流过滤 ---------- */
    printf("[4] 码流过滤\n");
    {
        /* 先写主码流帧，再写音频帧：最新节点是音频帧 */
        uint8_t *pM = make_buf(0x55, 512);
        uint8_t *pA = make_buf(0x66, 256);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, pM, 512, 5000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_AUDIO, CQ_FRAME_TYPE_AUDIO, pA, 256, 6000);
        free(pM);
        free(pA);

        /* 只订阅音频的新消费者：应能拿到音频帧 */
        CQ_ADAPTER_USER hAudio = 0;
        CHECK(CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_AUDIO, CQ_ADAPTER_START_NEWEST, 0,
                                  &hAudio) == CQ_ADAPTER_OK,
              "添加音频消费者成功");
        CQ_ADAPTER_FRAME_S stFrame;
        CHECK(CQAdapter_GetData(hAudio, &stFrame) == CQ_ADAPTER_OK, "音频消费者首读成功");
        CHECK(stFrame.s32Stream == CQ_ADAPTER_STREAM_AUDIO, "音频消费者只拿到音频帧");
        CHECK(stFrame.s32FrameType == CQ_FRAME_TYPE_AUDIO, "帧类型为音频");
        CQAdapter_ReleaseData(hAudio);
        CQAdapter_DeleteUser(hAudio);
    }

    /* ---------- 5. 预录 I 帧定位 ---------- */
    printf("[5] 预录回溯定位\n");
    {
        /* 清空后写入：P, P, I, P —— I 帧是第 3 帧 */
        CQAdapter_Clear();
        uint8_t *p = make_buf(0x55, 256);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, p, 256, 10000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, p, 256, 11000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, p, 256, 12000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, p, 256, 13000);
        free(p);

        /* LATEST_IDR：应从 I 帧（第 3 帧）开始 */
        CQ_ADAPTER_USER hUser = 0;
        CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_ALL_STREAM, CQ_ADAPTER_START_LATEST_IDR, 0, &hUser);
        CQ_ADAPTER_FRAME_S stFrame;
        CHECK(CQAdapter_GetData(hUser, &stFrame) == CQ_ADAPTER_OK, "LATEST_IDR 首读成功");
        CHECK(stFrame.s32FrameType == CQ_FRAME_TYPE_MAIN_I, "LATEST_IDR 从 I 帧开始");
        CQAdapter_ReleaseData(hUser);
        CQAdapter_DeleteUser(hUser);
    }

    /* ---------- 6. 队列状态与清空 ---------- */
    printf("[6] 状态与清空\n");
    {
        CQ_ADAPTER_STATUS_S stStatus;
        CHECK(CQAdapter_GetStatus(&stStatus) == CQ_ADAPTER_OK, "GetStatus 成功");
        CHECK(stStatus.s32TotalSpace == 16 * 1024 * 1024, "总容量为 16MB");
        CHECK(stStatus.s32UsedSpace > 0, "已用空间 > 0");
        CHECK(stStatus.s32HasIdr == 1, "缓冲区中存在 I 帧");
        CHECK(CQAdapter_Clear() == CQ_ADAPTER_OK, "Clear 成功");
        CHECK(CQAdapter_GetStatus(&stStatus) == CQ_ADAPTER_OK, "Clear 后 GetStatus 成功");
        CHECK(stStatus.s32NodeCount == 0, "Clear 后帧数为 0");
    }

    /* ---------- 7. 时长淘汰（HeadExpired） ---------- */
    printf("[7] 时长淘汰\n");
    {
        CQAdapter_Clear();
        /* 写入一批帧，随后等待超过最长保留时长(10s)，再写入触发淘汰
           注：淘汰只在有数据写入时触发，因此必须再写一帧才会生效 */
        uint8_t *p = make_buf(0x77, 1024);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I, p, 1024, 1000);
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, p, 1024, 2000);

        CQ_ADAPTER_STATUS_S stStatus;
        CQAdapter_GetStatus(&stStatus);
        CHECK(stStatus.s32NodeCount == 2, "淘汰前有 2 帧");

        /* 等待队头超过 10 秒（最长保留时长） */
        printf("  (等待 11 秒触发时长淘汰...)\n");
        sleep(11);

        /* 再写一帧触发回收循环中的时长淘汰判断 */
        CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_P, p, 1024, 3000);
        free(p);

        CQAdapter_GetStatus(&stStatus);
        CHECK(stStatus.s32NodeCount == 1, "超时队头被淘汰，只剩最新 1 帧");
        CHECK(stStatus.s32UsedSpace < 2 * 1024, "已用空间随淘汰下降");
    }

    /* ---------- 8. 反初始化 ---------- */
    printf("[8] 反初始化\n");
    CHECK(CQAdapter_DeInit() == CQ_ADAPTER_OK, "DeInit 成功");
    CHECK(CQAdapter_IsInited() == 0, "DeInit 后未初始化");
    CHECK(CQAdapter_DeInit() == CQ_ADAPTER_OK, "重复 DeInit 幂等");

    printf("=== 结果: %s (失败 %d 项) ===\n", (g_fail == 0) ? "PASS" : "FAIL", g_fail);
    return (g_fail == 0) ? 0 : 1;
}
