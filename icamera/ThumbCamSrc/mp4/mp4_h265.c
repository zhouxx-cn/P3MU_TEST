#include <limits.h>
#include <string.h>

#include "mp4_h265.h"

#define H265_NAL_BLA_W_LP  16
#define H265_NAL_CRA       21
#define H265_NAL_VPS       32
#define H265_NAL_SPS       33
#define H265_NAL_PPS       34

/* ------------------------------------------------------------------------- */
/* Annex-B NAL 遍历                                                          */
/* ------------------------------------------------------------------------- */

static int h265_find_start_code(const uint8_t *buf, int size, int from,
                                int *sc_start, int *nal_start)
{
    int i = from;

    while (i + 3 <= size)
    {
        if (buf[i] == 0x00 && buf[i + 1] == 0x00)
        {
            if (buf[i + 2] == 0x01)
            {
                *sc_start  = i;
                *nal_start = i + 3;
                return 1;
            }

            if (i + 4 <= size && buf[i + 2] == 0x00 && buf[i + 3] == 0x01)
            {
                *sc_start  = i;
                *nal_start = i + 4;
                return 1;
            }
        }
        i++;
    }

    return 0;
}

int MP4_H265IterateNal(const uint8_t *buf, int size, int *pos, MP4Nal *nal)
{
    int sc_start = 0;
    int nal_start = 0;
    int next_sc = 0;
    int end = 0;

    if (!buf || size <= 0 || !pos || !nal)
    {
        return -1;
    }

    while (1)
    {
        if (!h265_find_start_code(buf, size, *pos, &sc_start, &nal_start))
        {
            *pos = size;
            return 0;
        }

        /* 查找下一个起始码，作为当前 NAL 的结束位置 */
        if (h265_find_start_code(buf, size, nal_start, &next_sc, &end))
        {
            end = next_sc;
        }
        else
        {
            end = size;
        }

        /* 去除 NAL 尾部填充的 0x00（部分编码器会补零对齐） */
        while (end > nal_start && buf[end - 1] == 0x00)
        {
            end--;
        }

        *pos = (next_sc > 0) ? next_sc : size;

        if (end > nal_start)
        {
            nal->data = buf + nal_start;
            nal->size = end - nal_start;
            return 1;
        }

        /* 空 NAL（连续起始码）继续向后找 */
        if (*pos >= size)
        {
            return 0;
        }
    }
}

/* ------------------------------------------------------------------------- */
/* VPS/SPS/PPS 提取与宽高解析                                                */
/* ------------------------------------------------------------------------- */

static int h265_extra_add_vps(MP4H265Extra *extra, const uint8_t *data, int len)
{
    int i = 0;

    if (len <= 0 || len > MP4_MAX_VPS_SIZE || extra->vps_count >= MP4_MAX_VPS_COUNT)
    {
        return 0;
    }

    for (i = 0; i < extra->vps_count; i++)
    {
        if (extra->vps_len[i] == len && memcmp(extra->vps[i], data, (size_t)len) == 0)
        {
            return 0; /* 去重 */
        }
    }

    memcpy(extra->vps[extra->vps_count], data, (size_t)len);
    extra->vps_len[extra->vps_count] = len;
    extra->vps_count++;

    return 1;
}

static int h265_extra_add_sps(MP4H265Extra *extra, const uint8_t *data, int len)
{
    int i = 0;

    if (len <= 0 || len > MP4_MAX_SPS_SIZE || extra->sps_count >= MP4_MAX_SPS_COUNT)
    {
        return 0;
    }

    for (i = 0; i < extra->sps_count; i++)
    {
        if (extra->sps_len[i] == len && memcmp(extra->sps[i], data, (size_t)len) == 0)
        {
            return 0;
        }
    }

    memcpy(extra->sps[extra->sps_count], data, (size_t)len);
    extra->sps_len[extra->sps_count] = len;
    extra->sps_count++;

    return 1;
}

static int h265_extra_add_pps(MP4H265Extra *extra, const uint8_t *data, int len)
{
    int i = 0;

    if (len <= 0 || len > MP4_MAX_PPS_SIZE || extra->pps_count >= MP4_MAX_PPS_COUNT)
    {
        return 0;
    }

    for (i = 0; i < extra->pps_count; i++)
    {
        if (extra->pps_len[i] == len && memcmp(extra->pps[i], data, (size_t)len) == 0)
        {
            return 0;
        }
    }

    memcpy(extra->pps[extra->pps_count], data, (size_t)len);
    extra->pps_len[extra->pps_count] = len;
    extra->pps_count++;

    return 1;
}

int MP4_H265Scan(const uint8_t *buf, int size, MP4H265Extra *extra, int *is_key)
{
    int pos = 0;
    int found = 0;
    int key = 0;
    MP4Nal nal;

    if (!buf || size <= 0 || !extra)
    {
        return -1;
    }

    if (extra->length_size == 0)
    {
        extra->length_size = 4;
    }

    while (MP4_H265IterateNal(buf, size, &pos, &nal) == 1)
    {
        int type = 0;

        found = 1;
        if (nal.size < 2)
        {
            continue;
        }

        type = (nal.data[0] >> 1) & 0x3F;

        if (type >= H265_NAL_BLA_W_LP && type <= H265_NAL_CRA)
        {
            key = 1; /* IRAP：BLA/IDR/CRA 均作为随机访问点 */
        }
        else if (type == H265_NAL_VPS)
        {
            (void)h265_extra_add_vps(extra, nal.data, nal.size);
        }
        else if (type == H265_NAL_SPS)
        {
            (void)h265_extra_add_sps(extra, nal.data, nal.size);
        }
        else if (type == H265_NAL_PPS)
        {
            (void)h265_extra_add_pps(extra, nal.data, nal.size);
        }
        else
        {
            /* 普通 slice 无需处理 */
        }
    }

    if (!found)
    {
        return -1;
    }

    if (is_key)
    {
        *is_key = key;
    }

    return 0;
}

/* 去掉 H.265 防竞争字节 00 00 03 -> 00 00 */
static int h265_remove_epb(const uint8_t *in, int in_len, uint8_t *out, int out_cap)
{
    int i = 0;
    int n = 0;
    int zeros = 0;

    if (!in || !out || in_len <= 0 || out_cap <= 0)
    {
        return -1;
    }

    for (i = 0; i < in_len; i++)
    {
        if (zeros >= 2 && in[i] == 0x03)
        {
            zeros = 0;
            continue;
        }

        if (n >= out_cap)
        {
            return -1;
        }

        out[n++] = in[i];

        if (in[i] == 0x00)
        {
            zeros++;
        }
        else
        {
            zeros = 0;
        }
    }

    return n;
}

typedef struct
{
    const uint8_t *data;
    int            bytes;
    int            bitpos;
} MP4BitReader;

static int br_read_bit(MP4BitReader *br, int *bit)
{
    if (!br || br->bitpos >= br->bytes * 8)
    {
        return -1;
    }

    *bit = (br->data[br->bitpos >> 3] >> (7 - (br->bitpos & 7))) & 1;
    br->bitpos++;

    return 0;
}

static int br_read_bits(MP4BitReader *br, int n, uint32_t *value)
{
    uint32_t v = 0;
    int i = 0;
    int bit = 0;

    if (n < 0 || n > 32)
    {
        return -1;
    }

    for (i = 0; i < n; i++)
    {
        if (br_read_bit(br, &bit))
        {
            return -1;
        }
        v = (v << 1) | (uint32_t)bit;
    }

    *value = v;
    return 0;
}

static int br_skip_bits(MP4BitReader *br, int n)
{
    int i = 0;
    int bit = 0;

    for (i = 0; i < n; i++)
    {
        if (br_read_bit(br, &bit))
        {
            return -1;
        }
    }

    return 0;
}

static int br_read_ue(MP4BitReader *br, uint32_t *value)
{
    int zeros = 0;
    int bit = 0;
    uint32_t suffix = 0;

    while (1)
    {
        if (br_read_bit(br, &bit))
        {
            return -1;
        }

        if (bit)
        {
            break;
        }

        zeros++;
        if (zeros > 31)
        {
            return -1;
        }
    }

    if (zeros > 0 && br_read_bits(br, zeros, &suffix))
    {
        return -1;
    }

    *value = ((uint32_t)1 << zeros) - 1u + suffix;
    return 0;
}

/* 解析 H.265 profile_tier_level 语法结构，info 可为 NULL（只做跳过） */
static int h265_read_profile_tier_level(MP4BitReader *br, int max_sub_layers_minus1,
                                        MP4H265SpsInfo *info)
{
    uint32_t u = 0;
    uint8_t constraint[6] = {0};
    int bit = 0;
    int i = 0;
    int n = 0;
    int byte_pos = 0;
    int bit_pos = 0;
    int profile_present[8] = {0};
    int level_present[8] = {0};

    if (!br || max_sub_layers_minus1 < 0 || max_sub_layers_minus1 > 7)
    {
        return -1;
    }

    if (info)
    {
        memset(info, 0, sizeof(*info));
    }

    /* general_profile_space(2) + general_tier_flag(1) + general_profile_idc(5) */
    if (br_read_bits(br, 2, &u))
    {
        return -1;
    }
    if (info)
    {
        info->profile_space = (int)u;
    }

    if (br_read_bit(br, &bit))
    {
        return -1;
    }
    if (info)
    {
        info->tier_flag = bit;
    }

    if (br_read_bits(br, 5, &u))
    {
        return -1;
    }
    if (info)
    {
        info->profile_idc = (int)u;
    }

    if (br_read_bits(br, 32, &u))
    {
        return -1;
    }
    if (info)
    {
        info->profile_compatibility = u;
    }

    /* constraint flags：4 个标志 + 43 位保留 + 1 位 inbld，共 48 位 */
    for (n = 0; n < 48; n++)
    {
        if (br_read_bit(br, &bit))
        {
            return -1;
        }

        constraint[byte_pos] = (uint8_t)((constraint[byte_pos] << 1) | (uint8_t)bit);
        bit_pos++;
        if (bit_pos == 8)
        {
            byte_pos++;
            bit_pos = 0;
        }
    }

    if (info)
    {
        memcpy(info->constraint, constraint, sizeof(constraint));
    }

    if (br_read_bits(br, 8, &u)) /* general_level_idc */
    {
        return -1;
    }
    if (info)
    {
        info->level_idc = (int)u;
    }

    for (i = 0; i < max_sub_layers_minus1; i++)
    {
        if (br_read_bit(br, &profile_present[i]) ||
            br_read_bit(br, &level_present[i]))
        {
            return -1;
        }
    }

    if (max_sub_layers_minus1 > 0)
    {
        /* sub_layer_profile_present_flag 之后到 8 字节对齐的保留位 */
        for (i = max_sub_layers_minus1; i < 8; i++)
        {
            if (br_skip_bits(br, 2))
            {
                return -1;
            }
        }
    }

    for (i = 0; i < max_sub_layers_minus1; i++)
    {
        if (profile_present[i] && br_skip_bits(br, 88))
        {
            return -1;
        }

        if (level_present[i] && br_skip_bits(br, 8))
        {
            return -1;
        }
    }

    return 0;
}

int MP4_H265GetSpsSize(const uint8_t *sps, int sps_len, int *width, int *height)
{
    uint8_t rbsp[MP4_MAX_SPS_SIZE * 2];
    MP4BitReader br;
    int rbsp_len = 0;
    uint32_t u = 0;
    uint32_t chroma_format_idc = 1;
    uint32_t separate_colour_plane = 0;
    uint32_t pic_width = 0;
    uint32_t pic_height = 0;
    uint32_t conformance_window = 0;
    uint32_t conf_win_left = 0;
    uint32_t conf_win_right = 0;
    uint32_t conf_win_top = 0;
    uint32_t conf_win_bottom = 0;
    int max_sub_layers_minus1 = 0;
    int sub_width_c = 1;
    int sub_height_c = 1;
    int width_px = 0;
    int height_px = 0;
    int bit = 0;

    if (!sps || sps_len <= 2 || !width || !height)
    {
        return -1;
    }

    /* sps[0..1] 是 2 字节 NAL header，真正的 RBSP 从 sps[2] 开始 */
    rbsp_len = h265_remove_epb(sps + 2, sps_len - 2, rbsp, (int)sizeof(rbsp));
    if (rbsp_len < 6)
    {
        return -1;
    }

    memset(&br, 0, sizeof(br));
    br.data   = rbsp;
    br.bytes  = rbsp_len;
    br.bitpos = 0;

    /* sps_video_parameter_set_id(4) + sps_max_sub_layers_minus1(3) + nesting(1) */
    if (br_read_bits(&br, 4, &u) || br_read_bits(&br, 3, &u) ||
        br_read_bit(&br, &bit))
    {
        return -1;
    }
    max_sub_layers_minus1 = (int)u;

    if (h265_read_profile_tier_level(&br, max_sub_layers_minus1, NULL))
    {
        return -1;
    }

    if (br_read_ue(&br, &u)) /* sps_seq_parameter_set_id */
    {
        return -1;
    }

    if (br_read_ue(&br, &chroma_format_idc))
    {
        return -1;
    }

    if (chroma_format_idc == 3)
    {
        if (br_read_bit(&br, &bit))
        {
            return -1;
        }
        separate_colour_plane = (uint32_t)bit;
    }

    if (br_read_ue(&br, &pic_width) || br_read_ue(&br, &pic_height))
    {
        return -1;
    }

    if (br_read_bit(&br, &bit)) /* conformance_window_flag */
    {
        return -1;
    }
    conformance_window = (uint32_t)bit;

    if (conformance_window)
    {
        if (br_read_ue(&br, &conf_win_left) ||
            br_read_ue(&br, &conf_win_right) ||
            br_read_ue(&br, &conf_win_top) ||
            br_read_ue(&br, &conf_win_bottom))
        {
            return -1;
        }
    }

    /* 计算 Cropping Unit：4:2:0 -> 2,2；4:2:2 -> 2,1；4:4:4/单色 -> 1,1 */
    if (separate_colour_plane || chroma_format_idc == 0)
    {
        sub_width_c = 1;
        sub_height_c = 1;
    }
    else if (chroma_format_idc == 1)
    {
        sub_width_c = 2;
        sub_height_c = 2;
    }
    else if (chroma_format_idc == 2)
    {
        sub_width_c = 2;
        sub_height_c = 1;
    }
    else
    {
        sub_width_c = 1;
        sub_height_c = 1;
    }

    if (pic_width == 0 || pic_height == 0 ||
        pic_width > 16384 || pic_height > 16384)
    {
        return -1;
    }

    width_px  = (int)pic_width -
                (int)((conf_win_left + conf_win_right) * (uint32_t)sub_width_c);
    height_px = (int)pic_height -
                (int)((conf_win_top + conf_win_bottom) * (uint32_t)sub_height_c);

    if (width_px <= 0 || height_px <= 0 || width_px > 16384 || height_px > 16384)
    {
        return -1;
    }

    *width  = width_px;
    *height = height_px;

    return 0;
}

int MP4_H265GetSpsInfo(const uint8_t *sps, int sps_len, MP4H265SpsInfo *info)
{
    uint8_t rbsp[MP4_MAX_SPS_SIZE * 2];
    MP4BitReader br;
    int rbsp_len = 0;
    uint32_t u = 0;
    int max_sub_layers_minus1 = 0;
    int bit = 0;

    if (!sps || sps_len <= 2 || !info)
    {
        return -1;
    }

    rbsp_len = h265_remove_epb(sps + 2, sps_len - 2, rbsp, (int)sizeof(rbsp));
    if (rbsp_len < 6)
    {
        return -1;
    }

    memset(&br, 0, sizeof(br));
    br.data   = rbsp;
    br.bytes  = rbsp_len;
    br.bitpos = 0;

    /* sps_video_parameter_set_id(4) + sps_max_sub_layers_minus1(3) + nesting(1) */
    if (br_read_bits(&br, 4, &u) || br_read_bits(&br, 3, &u) ||
        br_read_bit(&br, &bit))
    {
        return -1;
    }
    max_sub_layers_minus1 = (int)u;

    if (h265_read_profile_tier_level(&br, max_sub_layers_minus1, info))
    {
        return -1;
    }

    if (br_read_ue(&br, &u)) /* sps_seq_parameter_set_id */
    {
        return -1;
    }

    if (br_read_ue(&br, &u)) /* chroma_format_idc */
    {
        return -1;
    }
    info->chroma_format_idc = (int)u;

    if (u == 3)
    {
        if (br_read_bit(&br, &bit)) /* separate_colour_plane_flag */
        {
            return -1;
        }
    }

    if (br_read_ue(&br, &u) || br_read_ue(&br, &u)) /* pic_width/height */
    {
        return -1;
    }

    if (br_read_bit(&br, &bit)) /* conformance_window_flag */
    {
        return -1;
    }

    if (bit)
    {
        int i = 0;

        for (i = 0; i < 4; i++) /* conf_win_left/right/top/bottom_offset */
        {
            if (br_read_ue(&br, &u))
            {
                return -1;
            }
        }
    }

    if (br_read_ue(&br, &u)) /* bit_depth_luma_minus8 */
    {
        return -1;
    }
    info->bit_depth_luma_minus8 = (int)u;

    if (br_read_ue(&br, &u)) /* bit_depth_chroma_minus8 */
    {
        return -1;
    }
    info->bit_depth_chroma_minus8 = (int)u;

    return 0;
}

/* ------------------------------------------------------------------------- */
/* Annex-B <-> AVCC                                                          */
/* ------------------------------------------------------------------------- */

int MP4_H265AvccSize(const uint8_t *in, int in_size, int *out_size, int *nal_count)
{
    int pos = 0;
    int total = 0;
    int count = 0;
    MP4Nal nal;

    if (!in || in_size <= 0 || !out_size || !nal_count)
    {
        return -1;
    }

    while (MP4_H265IterateNal(in, in_size, &pos, &nal) == 1)
    {
        if (nal.size <= 0 || nal.size > INT_MAX - 4)
        {
            return -1;
        }

        if (total > INT_MAX - 4 - nal.size)
        {
            return -1;
        }

        total += 4 + nal.size;
        count++;
    }

    if (count == 0)
    {
        return -1;
    }

    *out_size  = total;
    *nal_count = count;

    return 0;
}

int MP4_H265AnnexBToAvcc(const uint8_t *in, int in_size,
                         uint8_t *out, int out_cap, int *out_size)
{
    int pos = 0;
    int written = 0;
    MP4Nal nal;

    if (!in || in_size <= 0 || !out || out_cap <= 0 || !out_size)
    {
        return -1;
    }

    while (MP4_H265IterateNal(in, in_size, &pos, &nal) == 1)
    {
        if (nal.size <= 0)
        {
            continue;
        }

        if (written > out_cap - 4 || nal.size > out_cap - written - 4)
        {
            return -1;
        }

        mp4_wr32(out + written, (uint32_t)nal.size);
        written += 4;
        memcpy(out + written, nal.data, (size_t)nal.size);
        written += nal.size;
    }

    if (written <= 0)
    {
        return -1;
    }

    *out_size = written;
    return 0;
}

/* 读取一个 AVCC NAL。返回 1=成功，0=结束，-1=非法 */
static int avcc_next(const uint8_t *in, int in_size, int *pos, int length_size,
                     const uint8_t **nal, int *nal_size)
{
    uint32_t len = 0;
    int p = *pos;
    int i = 0;

    if (!in || !pos || !nal || !nal_size || length_size <= 0 || p < 0 || p > in_size)
    {
        return -1;
    }

    if (p == in_size)
    {
        return 0;
    }

    if (p > in_size - length_size)
    {
        return -1;
    }

    for (i = 0; i < length_size; i++)
    {
        len = (len << 8) | in[p + i];
    }

    p += length_size;

    if (len == 0 || len > 0x7FFFFFFFu || (int)len > in_size - p)
    {
        return -1;
    }

    *nal      = in + p;
    *nal_size = (int)len;
    *pos      = p + (int)len;

    return 1;
}

int MP4_H265AvccRequiredSize(const uint8_t *in, int in_size,
                             const MP4H265Extra *extra, int keyframe,
                             int *required)
{
    int pos = 0;
    int total = 0;
    int has_vps = 0;
    int has_sps = 0;
    int has_pps = 0;
    int count = 0;
    int i = 0;
    int r = 0;
    const uint8_t *nal = NULL;
    int nal_size = 0;
    int length_size = 4;

    if (!in || in_size <= 0 || !required)
    {
        return -1;
    }

    if (extra && extra->length_size > 0)
    {
        length_size = extra->length_size;
    }

    while ((r = avcc_next(in, in_size, &pos, length_size, &nal, &nal_size)) == 1)
    {
        int type = 0;

        if (nal_size < 2)
        {
            return -1;
        }

        type = (nal[0] >> 1) & 0x3F;

        if (type == H265_NAL_VPS)
        {
            has_vps = 1;
        }
        else if (type == H265_NAL_SPS)
        {
            has_sps = 1;
        }
        else if (type == H265_NAL_PPS)
        {
            has_pps = 1;
        }
        else
        {
            /* 其他 NAL 无需处理 */
        }

        if (total > INT_MAX - 4 - nal_size)
        {
            return -1;
        }

        total += 4 + nal_size;
        count++;
    }

    if (r < 0 || count == 0)
    {
        return -1;
    }

    if (keyframe && extra)
    {
        if (!has_vps)
        {
            for (i = 0; i < extra->vps_count; i++)
            {
                if (extra->vps_len[i] > 0)
                {
                    total += 4 + extra->vps_len[i];
                }
            }
        }

        if (!has_sps)
        {
            for (i = 0; i < extra->sps_count; i++)
            {
                if (extra->sps_len[i] > 0)
                {
                    total += 4 + extra->sps_len[i];
                }
            }
        }

        if (!has_pps)
        {
            for (i = 0; i < extra->pps_count; i++)
            {
                if (extra->pps_len[i] > 0)
                {
                    total += 4 + extra->pps_len[i];
                }
            }
        }
    }

    *required = total;
    return 0;
}

int MP4_H265AvccToAnnexB(const uint8_t *in, int in_size,
                         const MP4H265Extra *extra, int keyframe,
                         uint8_t *out, int out_cap, int *out_size)
{
    int pos = 0;
    int written = 0;
    int has_vps = 0;
    int has_sps = 0;
    int has_pps = 0;
    int i = 0;
    int r = 0;
    const uint8_t *nal = NULL;
    int nal_size = 0;
    int length_size = 4;
    static const uint8_t start_code[4] = {0x00, 0x00, 0x00, 0x01};

    if (!in || in_size <= 0 || !out || out_cap <= 0 || !out_size)
    {
        return -1;
    }

    if (extra && extra->length_size > 0)
    {
        length_size = extra->length_size;
    }

    /* 先判断 sample 内部是否已经带 VPS/SPS/PPS，避免重复插入 */
    while ((r = avcc_next(in, in_size, &pos, length_size, &nal, &nal_size)) == 1)
    {
        int type = 0;

        if (nal_size < 2)
        {
            return -1;
        }

        type = (nal[0] >> 1) & 0x3F;

        if (type == H265_NAL_VPS)
        {
            has_vps = 1;
        }
        else if (type == H265_NAL_SPS)
        {
            has_sps = 1;
        }
        else if (type == H265_NAL_PPS)
        {
            has_pps = 1;
        }
        else
        {
            /* 其他 NAL 无需处理 */
        }
    }

    if (r < 0)
    {
        return -1;
    }

    if (keyframe && extra)
    {
        if (!has_vps)
        {
            for (i = 0; i < extra->vps_count; i++)
            {
                int len = extra->vps_len[i];

                if (len <= 0)
                {
                    continue;
                }

                if (written > out_cap - 4 || len > out_cap - written - 4)
                {
                    return -1;
                }

                memcpy(out + written, start_code, 4);
                written += 4;
                memcpy(out + written, extra->vps[i], (size_t)len);
                written += len;
            }
        }

        if (!has_sps)
        {
            for (i = 0; i < extra->sps_count; i++)
            {
                int len = extra->sps_len[i];

                if (len <= 0)
                {
                    continue;
                }

                if (written > out_cap - 4 || len > out_cap - written - 4)
                {
                    return -1;
                }

                memcpy(out + written, start_code, 4);
                written += 4;
                memcpy(out + written, extra->sps[i], (size_t)len);
                written += len;
            }
        }

        if (!has_pps)
        {
            for (i = 0; i < extra->pps_count; i++)
            {
                int len = extra->pps_len[i];

                if (len <= 0)
                {
                    continue;
                }

                if (written > out_cap - 4 || len > out_cap - written - 4)
                {
                    return -1;
                }

                memcpy(out + written, start_code, 4);
                written += 4;
                memcpy(out + written, extra->pps[i], (size_t)len);
                written += len;
            }
        }
    }

    pos = 0;
    while ((r = avcc_next(in, in_size, &pos, length_size, &nal, &nal_size)) == 1)
    {
        if (written > out_cap - 4 || nal_size > out_cap - written - 4)
        {
            return -1;
        }

        memcpy(out + written, start_code, 4);
        written += 4;
        memcpy(out + written, nal, (size_t)nal_size);
        written += nal_size;
    }

    if (r < 0 || written <= 0)
    {
        return -1;
    }

    *out_size = written;
    return 0;
}
