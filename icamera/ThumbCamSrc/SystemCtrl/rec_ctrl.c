/**
 * @file    rec_ctrl.c
 * @brief   录像控制门面实现：recordmng 初始化 + MediaOps 注入 + 任务启停
 *
 * 设计原因：
 *   recordmng 的 SS_RECMNG_Init 是 9 回调注入接口，业务侧必须提供编码属性
 *   查询与编解码启停钩子。ThumbCam 的编码参数真值在 XrsSdk（xrs_video 的
 *   g_stVideo，setter 全部落到基线），故 getVideoInfoCb 直查 XrsSdk 快照，
 *   而非引入 mapi 层二次维护。
 *
 *   编码启停归状态机（拇指相机预览态也要编码），所以 startVencCb/stopVencCb
 *   空实现：录像只是 CircleQueue 的消费者，不反向控制编码。
 *
 * 时序约束：
 *   编码参数（格式/分辨率/码率）须在 rec_task_start 前设定完成；任务创建后
 *   中途改参数不影响已建 MP4 轨（轨道属性在建轨时一次性确定）。
 *
 * 风险与注意事项：
 *   - 音频 G711U 调试期：aencCnt=1，AAC 编码器可用后回退
 *   - 文件命名直接落 DTCF 语义目录（DCIM/100MEDIA），filemng 阶段 3 接入后
 *     改为 filemng 统一分配目录与索引，本回调届时只保留命名规则；
 *   - rec_task_stop 为同步封口（isSyncStop=TRUE），写盘慢时耗时数秒，
 *     状态机集成时须经事件/工作线程中转。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "rec_ctrl.h"
#include "ss_recordmng.h" /* SDK：SS_RECMNG_* / OT_RECMNG_TaskAttr */
#include "xrs_video.h"    /* Xrs_Video_GetEncParam：编码参数真值 */
#include "LogManager.h"

/* 本地日志归 REC 模块位 */
#define RC_LOG_E(format...) LOG_E(LOG_MODULE_RECORD, format)
#define RC_LOG_W(format...) LOG_W(LOG_MODULE_RECORD, format)
#define RC_LOG_I(format...) LOG_I(LOG_MODULE_RECORD, format)

/* ============================ 板级默认配置 ============================ */
/* 挂载点须与 storage_ctrl.c 的 STORAGE_CTRL_MNT_PATH 一致（暂各自定义，
 * filemng 接入后统一到一处）；录制目录沿 DTCF 语义（DCIM/100MEDIA） */
#define REC_CTRL_RECORD_DIR  "/tmp/app/disk/mmcblk0p1/DCIM/100MEDIA"
#define REC_CTRL_FILE_PREFIX "REC_"
#define REC_CTRL_FILE_SUFFIX ".mp4"

/* recorder_pro 每视频轨环形缓冲时长：4Mbps 下约 1MB，兼顾断流容忍与内存 */
#define REC_CTRL_BUFFER_TIME_MS (2000)
/* 封装写盘缓冲（demo 惯用 256KB/512KB；4Mbps 主码流取 512KB） */
#define REC_CTRL_VBUF_SIZE (512 * 1024)
/* 约定 vencHdl：ThumbCam 单主码流，feed 线程不按句柄区分，仅作占位传参 */
#define REC_CTRL_VENC_HDL (0)
#define REC_CTRL_AENC_HDL (0)         /* 音频 aenc 句柄（与 XrsSdk 约定，单音频源） */

/* ============================ 内部状态 ============================ */

static int s_inited;             /* 0 未初始化 / 1 已初始化 */
static td_handle s_taskHdl;      /* 运行中任务句柄，OT_INVALID_HANDLE 表示无任务 */

/* ============================ MediaOps 实现 ============================ */

/**
 * @brief  getVideoInfoCb：编码属性查询（recorder_pro 建 MP4 轨时调用）
 * @param[in]  vencHdl   约定句柄（见 REC_CTRL_VENC_HDL），不区分码流
 * @param[out] videoInfo 输出编码属性（payloadType + VBR rcAttr）
 * @return TD_SUCCESS 成功
 * @note   VBR 联合体按编码格式分别填 h264VbrAttr/h265VbrAttr；recordmng 侧
 *         按 payloadType 读对应分支，maxBitRate 即封装码率（kbps→bit 转换在 SDK 侧）
 */
static td_s32 rec_get_video_info_cb(td_handle vencHdl, OT_MEDIA_VideoInfo *videoInfo)
{
    (td_void)vencHdl;
    if (videoInfo == TD_NULL)
    {
        return TD_FAILURE;
    }

    XRS_VIDEO_ENC_PARAM_S enc;
    int ret = Xrs_Video_GetEncParam(&enc);
    if (ret != XRS_OK)
    {
        RC_LOG_E("Xrs_Video_GetEncParam failed: %d", ret);
        return TD_FAILURE;
    }
    if (enc.u32Fps == 0 || enc.u32Width == 0 || enc.u32Height == 0)
    {
        RC_LOG_E("invalid enc param: fps=%u %ux%u", enc.u32Fps, enc.u32Width, enc.u32Height);
        return TD_FAILURE;
    }

    (void)memset(videoInfo, 0, sizeof(*videoInfo));

    OT_MAPI_VENC_PayloadTypeAttr *payload = &videoInfo->vencChnAttr.payloadTypeAttr;
    payload->type = (enc.s32Codec == XRS_VIDEO_CODEC_H264) ? OT_MAPI_PAYLOAD_TYPE_H264
                                                           : OT_MAPI_PAYLOAD_TYPE_H265;
    payload->width = enc.u32Width;
    payload->height = enc.u32Height;
    payload->profile = 0; /* H264 baseline / H265 MP，默认档 */
    payload->sceneMode = OT_MAPI_VENC_SCENE_MODE_NORMAL;
    payload->byFrame = TD_TRUE;

    OT_MEDIA_RcAttr *rc = &videoInfo->vencChnAttr.rcAttr;
    rc->rcMode = OT_MAPI_VENC_RC_MODE_VBR;
    if (enc.s32Codec == XRS_VIDEO_CODEC_H264)
    {
        OT_MEDIA_H264VbrAttr *vbr = &rc->vencAttr.h264VbrAttr;
        vbr->vbrAttr.gop = enc.u32Gop;
        vbr->vbrAttr.statTime = 1; /* 秒，VBR 统计窗，默认值 */
        vbr->vbrAttr.srcFrameRate = enc.u32Fps;
        vbr->vbrAttr.dstFrameRate = enc.u32Fps;
        vbr->vbrAttr.maxBitRate = enc.u32Kbps;
    }
    else
    {
        OT_MEDIA_H265VbrAttr *vbr = &rc->vencAttr.h265VbrAttr;
        vbr->vbrAttr.gop = enc.u32Gop;
        vbr->vbrAttr.statTime = 1;
        vbr->vbrAttr.srcFrameRate = enc.u32Fps;
        vbr->vbrAttr.dstFrameRate = enc.u32Fps;
        vbr->vbrAttr.maxBitRate = enc.u32Kbps;
    }

    RC_LOG_I("video info: %s %ux%u fps=%u gop=%u kbps=%u",
             (payload->type == OT_MAPI_PAYLOAD_TYPE_H264) ? "H264" : "H265",
             enc.u32Width, enc.u32Height, enc.u32Fps, enc.u32Gop, enc.u32Kbps);
    return TD_SUCCESS;
}

/**
 * @brief  startVencCb：recordmng 请求开启编码供流
 * @note   空实现：编码启停由业务状态机控制（预览态也需编码），录像侧
 *         不反向操作编码；若编码未开，feed 线程会在队列上等待首帧
 */
static td_s32 rec_start_venc_cb(td_handle vencHdl, td_s32 frameCnt)
{
    (td_void)vencHdl;
    (td_void)frameCnt;
    RC_LOG_I("startVencCb (encode controlled by HSM, ignore)");
    return TD_SUCCESS;
}

/**
 * @brief  stopVencCb：recordmng 请求停止编码
 * @note   空实现，同 rec_start_venc_cb；停录像不会停预览编码
 */
static td_s32 rec_stop_venc_cb(td_handle vencHdl)
{
    (td_void)vencHdl;
    RC_LOG_I("stopVencCb (encode controlled by HSM, ignore)");
    return TD_SUCCESS;
}

/**
 * @brief  getAudioInfoCb：音频属性查询
 * @param[out] audioInfo 音频编码属性（recordmng 翻译为音轨信息）
 * @return TD_SUCCESS 成功
 * @note   G711U 调试期属性（AAC 编码器暂不可用，后续回退）：
 *         8KHz / 单声道 / 每帧 320 点 / 8bit；avgBytesPerSec=8000（G711 1 字节/采样）。
 *         必须与 XrsSdk Aenc_Chn_Open 实际参数一致，错一封 MP4 音轨时间轴就错乱
 */
static td_s32 rec_get_audio_info_cb(td_handle aencHdl, OT_MEDIA_AudioInfo *audioInfo)
{
    (td_void)aencHdl;
    if (audioInfo == TD_NULL)
    {
        return TD_FAILURE;
    }

    audioInfo->aencFormat = OT_MAPI_AUDIO_FORMAT_G711U;
    audioInfo->soundMode = OT_MAPI_AUDIO_SOUND_MODE_MONO;
    audioInfo->sampleRate = 8000;
    audioInfo->pointNumPerFrame = 320;
    audioInfo->sampleBitWidth = 8;
    audioInfo->avgBytesPerSec = 8000;
    return TD_SUCCESS;
}

/**
 * @brief  startAencCb：音频轨启动回调
 * @note   音频采集编码由 XrsSdk 常开，此处无需动作，返回成功放行建轨
 */
static td_s32 rec_start_aenc_cb(td_handle aencHdl)
{
    (td_void)aencHdl;
    return TD_SUCCESS;
}

/**
 * @brief  stopAencCb：音频轨停止回调
 * @note   同 startAencCb，编码启停归 XrsSdk，此处仅占位
 */
static td_s32 rec_stop_aenc_cb(td_handle aencHdl)
{
    (td_void)aencHdl;
    return TD_SUCCESS;
}

/**
 * @brief  逐级创建目录（等价 mkdir -p，仅支持绝对路径，层级浅直接展开）
 * @return 0 目录已就绪；-1 创建失败
 */
static int rec_mkdirs(const char *path)
{
    char buf[256];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(buf))
    {
        return -1;
    }
    memcpy(buf, path, len + 1);

    for (size_t i = 1; i < len; i++)
    {
        if (buf[i] != '/')
        {
            continue;
        }
        buf[i] = '\0';
        if (mkdir(buf, 0755) != 0 && errno != EEXIST)
        {
            RC_LOG_E("mkdir %s failed", buf);
            return -1;
        }
        buf[i] = '/';
    }
    if (mkdir(buf, 0755) != 0 && errno != EEXIST)
    {
        RC_LOG_E("mkdir %s failed", buf);
        return -1;
    }
    return 0;
}

/**
 * @brief  getFilenameCb：recorder_pro 建文件时索取文件名
 * @param[out] filename 输出文件名集合（单文件：recFileCnt=1）
 * @param[in]  privData 未使用
 * @return TD_SUCCESS 成功
 * @note   命名 REC_yyyymmdd_hhmmss.mp4；目录缺失时逐级创建（SD 挂载后
 *         首次录像时目录可能尚未建立）
 */
static td_s32 rec_get_filename_cb(OT_RECMNG_Filename *filename, const td_void *privData)
{
    (td_void)privData;
    if (filename == TD_NULL)
    {
        return TD_FAILURE;
    }

    if (rec_mkdirs(REC_CTRL_RECORD_DIR) != 0)
    {
        RC_LOG_E("mkdirs %s failed", REC_CTRL_RECORD_DIR);
        return TD_FAILURE;
    }

    time_t now = time(NULL);
    struct tm tm_now;
    if (localtime_r(&now, &tm_now) == NULL)
    {
        RC_LOG_E("localtime_r failed");
        return TD_FAILURE;
    }

    int ret = snprintf(filename->recFilename[0], OT_APPCOMM_MAX_FILENAME_LEN, "%s/%s%04d%02d%02d_%02d%02d%02d%s",
                       REC_CTRL_RECORD_DIR, REC_CTRL_FILE_PREFIX, tm_now.tm_year + 1900, tm_now.tm_mon + 1,
                       tm_now.tm_mday, tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec, REC_CTRL_FILE_SUFFIX);
    if (ret <= 0 || ret >= OT_APPCOMM_MAX_FILENAME_LEN)
    {
        RC_LOG_E("snprintf filename failed: %d", ret);
        return TD_FAILURE;
    }
    filename->recFileCnt = 1;
    filename->independentThmCnt = 0;
    RC_LOG_I("record file: %s", filename->recFilename[0]);
    return TD_SUCCESS;
}

/* ============================ 初始化与任务控制 ============================ */

int rec_ctrl_init(void)
{
    if (s_inited)
    {
        RC_LOG_W("rec_ctrl already inited");
        return 0;
    }

    OT_RECMNG_MediaOps ops;
    (void)memset(&ops, 0, sizeof(ops));
    ops.getVideoInfoCb = rec_get_video_info_cb;
    ops.startVencCb = rec_start_venc_cb;
    ops.stopVencCb = rec_stop_venc_cb;
    ops.getAudioInfoCb = rec_get_audio_info_cb;
    ops.startAencCb = rec_start_aenc_cb;
    ops.stopAencCb = rec_stop_aenc_cb;
    /* 私有数据轨首期不启用：三个回调置空，recordmng 内部按空指针跳过 */

    td_s32 ret = SS_RECMNG_Init(&ops);
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_Init failed: 0x%08x", ret);
        return -1;
    }

    /* SDK 事件（FILE_BEGIN/END/TASK_START/...）经 eventhub_shim 落自有 hub，
     * 阶段 2 仅注册保证事件不丢；阶段 4 HSM 按需订阅 */
    ret = SS_RECMNG_RegisterEvent();
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_RegisterEvent failed: 0x%08x", ret);
        (void)SS_RECMNG_Deinit();
        return -1;
    }

    s_taskHdl = OT_INVALID_HANDLE;
    s_inited = 1;
    RC_LOG_I("rec_ctrl init ok");
    return 0;
}

int rec_task_start(void)
{
    if (!s_inited)
    {
        RC_LOG_E("rec_ctrl not inited");
        return -1;
    }
    if (s_taskHdl != OT_INVALID_HANDLE)
    {
        RC_LOG_W("record task already running");
        return -1;
    }

    OT_RECMNG_TaskAttr attr;
    (void)memset(&attr, 0, sizeof(attr));
    attr.recType = OT_REC_TYPE_NORMAL;
    attr.splitAttr.enSplitType = OT_REC_SPLIT_TYPE_NONE; /* 首期不分片，业务接入后按需开启 */
    attr.splitAttr.maxFileSizeGB = 0;
    attr.fileCnt = 1;

    OT_RECMNG_FileAttr *file = &attr.fileAttr[0];
    file->bufCfg[0].bufType = OT_RECMNG_BUF_TYPE_OS; /* 无 MMZ 依赖，OS 堆缓冲 */
    file->dataSrc.vencCnt = 1;
    file->dataSrc.vencHdl[0] = REC_CTRL_VENC_HDL;
    file->dataSrc.bufferTimeMsec[0] = REC_CTRL_BUFFER_TIME_MS;
    file->dataSrc.aencCnt = 1;      /* G711U 音轨（调试期；回退 AAC 时仅改本属性+getAudioInfoCb） */
    file->dataSrc.aencHdl[0] = REC_CTRL_AENC_HDL;
    file->dataSrc.privDataCnt = 0;
    file->dataSrc.embeddedThmHdl = OT_INVALID_HANDLE;
    file->playFps = -1;                 /* 用编码帧率 */
    file->muxerCfg.muxerType = OT_RECMNG_MUXER_MP4;
    file->muxerCfg.muxerCfg.mp4Cfg.repairUnit = 0; /* 首期不开断电修复（filemng 阶段一并定） */
    file->muxerCfg.preAllocUnit = 0;
    file->muxerCfg.vbufSize = REC_CTRL_VBUF_SIZE;

    attr.getFilename.getFilenameCb = rec_get_filename_cb;
    attr.getFilename.privData = NULL;
    attr.thmType = OT_RECMNG_THM_TYPE_NONE; /* 缩略图由拍照通道独立生成 */
    attr.loopAttr.isLoop = TD_FALSE;
    attr.preRecTimeSec = 0;                 /* 预录由 CircleQueue IDR_BEFORE_OFFSET 策略承接，暂不启用 */

    td_s32 ret = SS_RECMNG_CreateTask(&attr, &s_taskHdl);
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_CreateTask failed: 0x%08x", ret);
        s_taskHdl = OT_INVALID_HANDLE;
        return -1;
    }

    ret = SS_RECMNG_StartTask(s_taskHdl);
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_StartTask failed: 0x%08x", ret);
        (void)SS_RECMNG_DestroyTask(s_taskHdl);
        s_taskHdl = OT_INVALID_HANDLE;
        return -1;
    }

    RC_LOG_I("record task started, hdl=0x%x", s_taskHdl);
    return 0;
}

int rec_task_stop(void)
{
    if (!s_inited)
    {
        RC_LOG_E("rec_ctrl not inited");
        return -1;
    }
    if (s_taskHdl == OT_INVALID_HANDLE)
    {
        RC_LOG_W("no running record task");
        return -1;
    }

    /* 同步封口：保证 MP4 moov 写完可播；写盘慢时本调用耗时数秒 */
    td_s32 ret = SS_RECMNG_StopTask(s_taskHdl, TD_FALSE, TD_TRUE);
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_StopTask failed: 0x%08x", ret);
    }

    ret = SS_RECMNG_DestroyTask(s_taskHdl);
    if (ret != TD_SUCCESS)
    {
        RC_LOG_E("SS_RECMNG_DestroyTask failed: 0x%08x", ret);
    }
    s_taskHdl = OT_INVALID_HANDLE;
    RC_LOG_I("record task stopped");
    return (ret == TD_SUCCESS) ? 0 : -1;
}
