# xrssdk

拇指相机（ThumbCam）专用媒体/硬件抽象层，替代冗余的 `zwsdk`。

- 产物：`libxrssdk.a`（纯 C 静态库），落到 `iCamera/DVR_SDK/lib_Hi3516CV610-static/P3MU/`
- 只做**媒体/硬件**：不操作 LVGL / UI / 状态机，不做 MP4 封装
- **只依赖基线库**，不链接 CircleQueue 等任何业务模块
- 基线：`Hi3516CV608/610`，`baseline/P3MU/BASELINE_P3MU_V1.4.0_20260616_110049_GITece520a`
- 设计依据：`doc/xrssdk模块规划.md`

## 1. 分层

```
上层（状态机 / 录像 / UI）
        │  只 include xrssdk/include/*.h
┌───────┴────────────────────────────────────────┐
│ video   audio   snapshot   osd   isp           │  业务语义 + 参数策略
├────────────────────────────────────────────────┤
│ media (VI/VPSS/VENC)      halmod (板级硬件)     │  直接调用基线
├────────────────────────────────────────────────┤
│ stream（组帧，通过回调交给消费方）               │
└────────────────────────────────────────────────┘
        │
   基线 SDK（mavi / misc / mbase / mauth）
```

### 模块职责边界

| 模块 | 职责 | 对应基线 |
| --- | --- | --- |
| `media` | 视频通路：VI / VPSS / VENC | `vi.h` `vpss.h` `venc.h` |
| `halmod` | **板级硬件**：IR-Cut / 补光灯 / 温度 / 光感 / 充电 | `misc/halmod.h` |
| `audio` | 音频通路：AI / AENC | `ai.h` `aenc.h` |
| `isp` | 图像参数：亮度 / 镜像 | `visp.h` |
| `osd` | 编码流 OSD：水印 / 时间戳 | `vosd.h` |
| `stream` | 帧头构造 + 交付给注册的消费方 | 无（不依赖任何模块） |
| `config` | ini 解析 | 无 |

> 重要：`halmod` 是**板级硬件**模块，不是「基线封装层」。
> 基线的 `HalMod_*` 即为此语义（ADC/电池/LED/温度/IR-Cut）。
> 早期曾把 VI/VPSS/VENC 封装误命名为 halmod，现已拆到 `media`。

**各模块直接访问基线**，不再经过统一的转发层；基线头只在各自 `.c` 内出现。

## 2. 码流交付：回调注册（不依赖 CircleQueue）

xrssdk 不持有队列、不链接队列库。消费方把自己的生产者函数注册进来：

```c
/* CircleQueue 适配层（消费方）侧 */
static int32_t MyProducer(const uint8_t *pData, int32_t s32Len, int32_t s32Stream,
                          int32_t s32FrameType, int64_t s64Ts, void *pUser)
{
    /* pData 已含 28 字节帧头；直接转投队列即可 */
    return CQAdapter_AddFrame(0, s32Stream, s32FrameType, pData, s32Len, s64Ts) == CQ_ADAPTER_OK
           ? 0 : -1;
}

Xrs_Sdk_Init();
Xrs_Stream_RegisterSink(MyProducer, NULL);   /* 关键：把生产者注册进来 */
```

- 未注册时帧被**丢弃**（不报错），xrssdk 可独立运行
- 回调在基线取流线程执行，必须快速返回；数据仅在回调期间有效
- 回调返回非 0 表示拒收，该帧丢弃但不影响后续帧

## 3. 出流 Pipeline

```
主码流 2304x1296
  VI → VPSS(Chn0) → VENC(MAIN) → 回调 → 加 XRS_FRAME_HEAD_S → 已注册的消费方
音频 G711U
  AI → AENC(Chn0) → 回调 → 加 XRS_FRAME_HEAD_S → 同一消费方（s32Stream 区分）
子码流 240x320（不编码、不进队列）
  VPSS(Chn1) → 拉模式取帧线程 → Xrs_VideoFrameCallback(NV12) → UI
Snapshot
  VPSS(临时 Chn2) → Vpss_Chn_Get_Frm → Venc_FrameEncToJpeg → 纯 JPEG
```

**VPSS 归属**：VI/VPSS 组与主/子通道由 `media` 统一创建，`video`（主/子码流）与
`snapshot`（抓拍通道）共用，避免同一组号被两处初始化。

## 4. 参数真正下发到基线

所有 setter 都会立即尝试下发，不会只停在内存里：

| 参数 | 未编码时 | 编码中 |
| --- | --- | --- |
| 码率 / GOP / 帧率 | 保存，Start 时生效 | **热更新**（`Venc_Chn_Set_EncodeParam` / `Set_IFrmInter` / `Set_FrmRate`） |
| 编码格式 / 分辨率 | 保存，Start 时生效 | **重建编码通道**后生效 |
| 音频编码格式 / 采样率 | 保存，StartAudio 时生效 | 需先 Stop |
| 音量 | 保存 | **热更新**（`Ai_Set_Volume`） |
| 亮度 | — | **热更新**（`Visp_Set_ImageParam`，读改写保留其它画质项） |
| 镜像 | — | **热更新**（`Visp_Set_TuneHVFLIP`） |
| OSD 文字/开关 | — | **热更新**（`Vosd_Chn_SetBitMapByText`） |

ini 中的参数在 `Xrs_Video_Init` / `Xrs_Audio_Init` 时读入，首次 `StartEncode` /
`StartAudio` 时带到基线，因此修改配置文件确实会改变实际码流。

### 明确不支持运行时修改的项

| 接口 | 原因 |
| --- | --- |
| `Xrs_ISP_SetWhiteBalance` | 白平衡属于 ISP Tune 域，基线无通用运行时接口 |
| `Xrs_ISP_SetAntiFlicker` | 防闪需 AE 配置结构，未开放 |
| `Xrs_ISP_SetColorTemperature` | 需 AWB Tune 配置 |

以上接口会返回 `XRS_ERR_UNSUPPORT` 并打警告，**不会静默假装成功**。

## 5. 对外接口

| 头文件 | 接口 | 说明 |
| --- | --- | --- |
| `xrs_sdk.h` | `Xrs_Sdk_Init` / `DeInit` / `IsInited` | 总入口 |
| | `Xrs_Stream_RegisterSink` | 注册码流消费方（替代直接依赖队列） |
| `xrs_video.h` | `Xrs_Video_StartEncode` / `StopEncode` | 主码流按需启停 |
| | `Xrs_Video_SetEncodeCodec` / `SetResolution` / `SetBitrate` / `SetFrameRate` / `SetGop` | **立即下发** |
| | `Xrs_Video_StartSubStream(cb,user)` / `StopSubStream` | 子码流 NV12 回调给 UI |
| `xrs_audio.h` | `Xrs_Audio_Start` / `Stop` / `SetCodec` / `SetSampleRate` / `SetVolume` / `GetVolume` | G711U |
| `xrs_snapshot.h` | `Xrs_Snapshot_Capture` / `Release` | JPEG 需 Release |
| `xrs_osd.h` | `Xrs_Osd_Enable` / `SetWatermark` / `SetTimeStamp` / `RefreshTimeStamp` / `SetPictureSize` | 编码流 OSD |
| `xrs_isp.h` | `Xrs_ISP_SetBrightness` / `SetMirror` / `GetBrightness` | 立即生效 |
| | `Xrs_ISP_SetWhiteBalance` / `SetAntiFlicker` / `SetColorTemperature` | 返回 UNSUPPORT |

错误码见 `xrs_type.h`，基址 `20000`。

## 6. 关键契约

1. **主码流按需编码**：`StartEncode` 时才建立 VI/VPSS/VENC 通路并开编码，开机不占编码资源。
2. **`StopEncode` 不清队列**：消费方仍需读完残留帧；状态机须先停取流再停编码。
3. **子码流回调数据仅在回调期间有效**：基线 `Rel_Frm` 后立即回收，UI 跨帧持有必须自行拷贝。
4. **抓拍不受编码状态影响**：内部临时打开全分辨率 VPSS 通道，非录像态也能拍。
5. **组帧全程不 malloc**：视频 2MB / 音频 8KB 静态缓冲，结构上无泄漏。
6. **初始化失败逆序回滚**：任一步失败都回滚，不留半初始化状态。
7. **halmod 外设可选**：机型无某外设时返回 `XRS_ERR_UNSUPPORT`，不阻塞启动。

## 7. 配置

固定路径 `/mnt/mtd/config/xrssdk.ini`，示例见同目录 `xrssdk.ini`。
文件不存在或某项缺失时使用内置默认值。

| 段 | 键 | 默认 |
| --- | --- | --- |
| `XRS_VIDEO` | `MainWidth` / `MainHeight` / `MainFps` / `MainBitrateKbps` / `MainGop` | 2304 / 1296 / 30 / 4096 / 50 |
| | `MainEncodeType`（0=H264 1=H265） | 1（H265） |
| | `SubWidth` / `SubHeight` | 240 / 320 |
| `XRS_AUDIO` | `AudioType`（0=G711U 1=G711A 2=AAC） / `SampleRate` / `Volume` | 0 / 8000 / 50 |
| `XRS_SNAPSHOT` | `JpegQuality` | 90 |
| `XRS_OSD` | `WatermarkEnable` / `TimeStampEnable` / `Watermark` | 0 / 1 / 空 |

## 8. 帧头

`XRS_FRAME_HEAD_S`（28 字节 packed）与 `modules/REC/include/common.h` 的
`H264DATAPACKETHEADER` 布局完全一致，录像模块可直接解析。

| 字段 | 取值 |
| --- | --- |
| `DataPacketStartCode` | 固定 `0xB7010000` |
| `FrameType` | `0x01`=I `0x02`=P `0x08`=音频 |
| `byLoadType` | H264=`0x00` H265=`0x04` G711A=`0x01` G711U=`0x02` |
| `ShowTime` | 相对上一帧偏差，90KHz，末位或 1；64 位微秒差计算，跨秒安全 |
| `nOverloadLen` | 负载长度 |

I 帧判定以基线 `MSSTD_S.FrameType` 为准，不做 NAL 解析（H265 下不可靠）。

## 9. 构建

```bash
cd iCamera/DVR_SDK/xrssdk
make release      # 交叉编译，产物 libxrssdk.a
make clean
```

`DVR_SDK/makefile` 的 `MODS` 已包含 `xrssdk`。编译选项沿用项目统一约束
（`-Werror -Wall ...`），当前零告警。

## 10. 已知限制

| 项 | 说明 |
| --- | --- |
| ISP Tune 类参数 | 白平衡/防闪/色温无通用运行时接口，返回 UNSUPPORT |
| 看门狗 | 基线 `HalMod_WatchDog_*` 在 `#if 0` 中未启用，本模块未提供 |
| 电池信息 | 基线 `HalMod_Get_BatteryInfo` 有符号无声明，未接入 |
| 光感照度 | 基线仅启用状态接口（`LSensorStat`），拿不到 lux 值 |
| Visp 初始化 | 由平台既有 ISP 链路负责，xrssdk 不重复 Open |
| MP4 未对接 | 录像模块自行从消费方取流封装 |
| 子码流 VENC | 未创建，仅保留扩展点 |
| 2038 问题 | 帧头 `u32RealTimeSec` 为 32 位 `unsigned long`，与 REC 现有定义一致，未擅改 |
