#ifndef __MP4_H265_H__
#define __MP4_H265_H__

#include <stdint.h>

#include "mp4_common.h"
#include "mp4_h264.h"   /* 复用 MP4Nal 定义 */

#ifndef MP4_MAX_SPS_COUNT
#define MP4_MAX_SPS_COUNT   4
#endif
#ifndef MP4_MAX_PPS_COUNT
#define MP4_MAX_PPS_COUNT   4
#endif
#ifndef MP4_MAX_SPS_SIZE
#define MP4_MAX_SPS_SIZE    256
#endif
#ifndef MP4_MAX_PPS_SIZE
#define MP4_MAX_PPS_SIZE    128
#endif

#define MP4_MAX_VPS_COUNT   4
#define MP4_MAX_VPS_SIZE    256

/* H.265 参数集：写入时从码流中提取，存入 hvcC；回放时用于补齐关键帧 */
typedef struct
{
    uint8_t vps[MP4_MAX_VPS_COUNT][MP4_MAX_VPS_SIZE];
    int     vps_len[MP4_MAX_VPS_COUNT];
    int     vps_count;

    uint8_t sps[MP4_MAX_SPS_COUNT][MP4_MAX_SPS_SIZE];
    int     sps_len[MP4_MAX_SPS_COUNT];
    int     sps_count;

    uint8_t pps[MP4_MAX_PPS_COUNT][MP4_MAX_PPS_SIZE];
    int     pps_len[MP4_MAX_PPS_COUNT];
    int     pps_count;

    int     length_size; /* hvcC lengthSizeMinusOne+1，正常为 4 */
} MP4H265Extra;

/* SPS 中用于生成 hvcC 的通用配置信息 */
typedef struct
{
    int      profile_space;
    int      tier_flag;
    int      profile_idc;
    uint32_t profile_compatibility;
    uint8_t  constraint[6];
    int      level_idc;
    int      chroma_format_idc;
    int      bit_depth_luma_minus8;
    int      bit_depth_chroma_minus8;
} MP4H265SpsInfo;


/*
 * 遍历 Annex-B 码流。
 * @param pos [IN/OUT] 起始/下一次扫描位置
 * @return 1=找到一个 NAL，0=遍历结束，-1=参数错误
 * @note 同时兼容 3 字节(00 00 01)与 4 字节(00 00 00 01)起始码，
 *       会自动裁掉 NAL 尾部的 0x00 填充。
 */
int MP4_H265IterateNal(const uint8_t *buf, int size, int *pos, MP4Nal *nal);

/*
 * 扫描一帧 Annex-B 数据：提取 VPS/SPS/PPS，并判断是否包含 IRAP 帧。
 * extra 会被增量更新（相同参数集自动去重）。
 * @return 0=成功，-1=没有找到任何合法 NAL
 */
int MP4_H265Scan(const uint8_t *buf, int size, MP4H265Extra *extra, int *is_key);

/* 从 SPS NAL(含 2 字节 NAL header) 解析宽高。成功返回 0 */
int MP4_H265GetSpsSize(const uint8_t *sps, int sps_len, int *width, int *height);

/* 从 SPS 解析 hvcC 所需的 profile/tier/level/chroma/bitdepth 信息。成功返回 0 */
int MP4_H265GetSpsInfo(const uint8_t *sps, int sps_len, MP4H265SpsInfo *info);

/* Annex-B -> AVCC(4 字节长度前缀)，用于写入 mdat */
int MP4_H265AvccSize(const uint8_t *in, int in_size, int *out_size, int *nal_count);
int MP4_H265AnnexBToAvcc(const uint8_t *in, int in_size,
                         uint8_t *out, int out_cap, int *out_size);

/* 计算 AVCC -> Annex-B 所需输出大小（关键帧会自动补 VPS/SPS/PPS） */
int MP4_H265AvccRequiredSize(const uint8_t *in, int in_size,
                             const MP4H265Extra *extra, int keyframe,
                             int *required);

/* AVCC -> Annex-B，用于回放抛出裸流 */
int MP4_H265AvccToAnnexB(const uint8_t *in, int in_size,
                         const MP4H265Extra *extra, int keyframe,
                         uint8_t *out, int out_cap, int *out_size);

#endif /* __MP4_H265_H__ */
