# HiXuanyuanSDK

## 模块功能
海思 HiXuanyuanV100R003C00SPC010 录像/存储栈移植集合：以 L2 路线（SDK 源码随工程交叉编译 + 预编译库直链）提供录像任务管理、文件索引、SD 卡存储管理能力，供业务层（SystemCtrl rec_ctrl/storage_ctrl 门面）接入。

## 目录结构
```
HiXuanyuanSDK/
├── module/        上层业务模块（可改源码，随工程编译）
│   ├── recordmng    录像任务管理 SS_RECMNG_*（含媒体操作注入、数据源适配）
│   ├── filemng      文件索引 SS_FILEMNG_*（DTCF 命名规则；DCF 版被 Kconfig choice 排除）
│   ├── storagemng   存储设备管理 SS_STORAGEMNG_*
│   ├── storage      存储底层 SS_STORAGE_*（含 C++ FSM：OtStateMachine/MessageLooper）
│   ├── utils        SDK 公共工具（ss_appcomm_util/ss_du/ss_sync）
│   └── log          SDK 日志出口（SS_LOG_Print + SS_LOG_PrintfInfo/SetEnabledLevel）
├── middleware/    中间件（闭源预编译库 + 成对接口头，库不提供源码）
│   ├── recorder_pro/  librecorder_pro.a + ss_recorder_pro.h（录像器内核）
│   ├── mp4/           libmp4.a + ss_mp4_format.h（MP4 封装）
│   ├── fileformat/    libfileformat.a（流格式底层，被 libmp4 依赖）
│   ├── dcf/           libdcf_core/impl/wrapper.a + ss_dcf_wrapper.h（DCF 索引，未启用）
│   ├── dtcf/          libdtcf.a + ss_dtcf.h（DTCF 索引）
│   ├── fstool/        libfstool.a + ss_fstool.h（格式化/检查工具）
│   ├── exfattool/     libexfat.a + ss_exfat.h（exFAT 格式化）
│   ├── eventhub/      ss_eventhub.h（仅头；SS_EVTHUB_* 实现由 ../eventhub/eventhub_shim.c 提供）
│   ├── media/         ot_media_*/ss_media_*（媒体类型定义头，无库）
│   ├── uproc/         libuproc.a + ss_userproc.h（proc 调试节点，storage 模块在用）
│   ├── ottimer/       libottimer.a（recorder_pro 内部 SS_TIMER_* 依赖；无对外头引用）
│   └── common/        跨组件公共基础（libmwlog.a + ot_type/ot_mw_type/ot_defs/ot_error_def/
│                      ot_track_source/ss_log/ot_appcomm_define/ot_appcomm_errno_define 头）
├── ndk/           海思 NDK mapi 头最小闭包（13 源头 + adapt/ 11 头，仅保留工程引用链）
└── stub/          替身头（ss_mpi_ae/isp/snap/vi/sys_mem、ot_mapi_disp_arch：
                    recordmng 被动 include 链引用、无调用；防未定义符号）
```

## SDK 原树映射（升级 SDK 时按此对照重放补丁）
| 本目录 | HiXuanyuanV100R003C00SPC010 原树路径 |
|---|---|
| `module/recordmng` | `source/camera/component/recordmng` |
| `module/filemng` | `source/camera/component/filemng` |
| `module/storagemng` | `source/camera/component/storagemng` |
| `module/storage` | `platform/middleware/component/storage` |
| `module/utils` | `source/camera/component/utils` |
| `module/log` | `source/component/log` |
| `middleware/recorder_pro` | `platform/middleware/component/recorder_pro`（include + lib/hi3516cv610/gcc_musl） |
| `middleware/mp4` | `platform/middleware/component/fileformat/mp4`（include + lib） |
| `middleware/fileformat` | `platform/middleware/component/fileformat/common/lib/hi3516cv610/gcc_musl` |
| `middleware/dcf` `dtcf` `fstool` `exfattool` | `platform/middleware/component/<同名>/`（include + lib） |
| `middleware/eventhub` | `platform/middleware/component/eventhub`（仅取头，库不链） |
| `middleware/media` | `source/camera/component/media/include` |
| `middleware/uproc` | `platform/middleware/common/uproc`（include + lib） |
| `middleware/ottimer` | `platform/middleware/common/ottimer/lib/hi3516cv610/gcc_musl/libottimer.a`（recorder_pro 运行期依赖） |
| `middleware/common` | `platform/middleware/common/include`（ot_mw_type/ot_defs/ot_error_def/ot_track_source）+ `platform/middleware/common/log`（ss_log.h + libmwlog.a）+ `source/component/include/ot_appcomm_define.h、ot_appcomm_errno_define.h` + `platform/middleware/sample/media_adpt/include/ot_type.h`（工程适配版） |
| `ndk/` | `platform/middleware/ndk/code/include`（+ adapt 子目录） |
| `stub/` | 工程自建替身（原树无对应文件） |

### 相对原树的裁剪（未收录项，升级时勿盲目全拷）
- **库**：libmbuf/libmessagehandler 两库剔除（闭源库对 MBUF/MsgHandler 无未定义引用）。libottimer 保留（recorder_pro 内部 SS_TIMER_* 依赖，仅无对外头引用）；libmwlog 保留（fstool/exfat 运行期引用 SS_LOG_PrintfInfo/SetEnabledLevel）
- **头**：ot_condition/ot_mutex/ot_list/linux_cbb_list、common_mbuffer/common_msghandler/common_ottimer、ot_algcomm_log.h、ss_mpi_sys.h（均零引用）；mw_common_include/h8、h9 芯片子目录（ot_mw_type.h 逐字节相同，且原文件为指向 h9 的软链，已换成实体文件）
- **ndk 头**：36 → 24（13 源头 + 11 adapt），仅保留 recordmng 头链实际引用的 mapi 声明；vdec/vgs/hdmi/ahd/serdes 及 inner 子树未收录

## 依赖模块
- `eventhub`：SDK 组件的 SS_EVTHUB_* 事件由 `eventhub/eventhub_shim.c` 转发到自有事件总线（**不链 SDK libeventhub.a**）
- `CircleQueue`/`PUB`：recordmng 数据源适配（recordmng_source.c 消费 CQ 码流，帧头用 PUB 的 PRIVATEFRAMEHEADER）
- baseline MPP（securec.h 等原生头 + libsecurec.a）
- PUB/LogManager（SS_LOG_Print 目前直出 stdout，正式版建议收敛到 LogManager 后移除直出）

## 对外 API
本模块为 SDK 原样集成 + 数据源适配，业务侧入口：
- 录像：`SS_RECMNG_Init/Deinit/CreateTask/StartTask/StopTask`（见 `module/recordmng/include/ss_recordmng.h`，媒体操作经 `OT_RECMNG_MediaOps` 注入，音频源经 `RECMNG_StartAudioSrc/StopAudioSrc` 登记）
- 文件：`SS_FILEMNG_Init/SetDiskState/GenerateFileName/AddFile/DelGrps*/Repair`（见 `module/filemng/include/ss_filemng_dtcf.h`）
- 存储：`SS_STORAGEMNG_Init/...`（见 `module/storagemng/include/ss_storagemng.h`，底层 `SS_STORAGE_*`）

## 资源开销
- ROM：middleware 闭源库（recorder_pro/mp4/fileformat/dcf/dtcf/exfat/fstool/uproc）+ module 源码，链接后增量待真机 strip 后实测
- RAM：recorder_pro 环形缓冲（按码率×预录时长配置）+ dtcf 数据库；128M 板需压测
- 线程：storage FSM/监控线程（SDK 内建），recordmng 异步销毁线程未启用

## 编译依赖
- 工具链 arm-v01c02s020-linux-musleabi-（与工程一致）
- Kconfig 等价宏由本目录 makefile 以 `-D` 提供（CONFIG_RECORDMNG_MP4/CONFIG_DTCF/CONFIG_FILEMNG_DTCF/CONFIG_SENSOR_CNT/CONFIG_MUXER/CONFIG_DEMUXER），**不依赖 autoconf.h**（原 SDK 配置头已移除）
- 链接顺序无关（xrscam 链接用 `-Wl,--start-group`）；闭源库副本安装到 `../lib_Hi3516CV608-static/$(PRODUCT_TYPE)/hisdk/`，由顶层链接 find 自动收集，升级 SDK 时与本目录成对替换
- C++：storage FSM 为 C++ 实现，顶层链接用 $(CXX) 驱动（已具备）

## 移植补丁清单（升级 SDK 时需重放）
1. `module/filemng/src/ss_filemng_dtcf.c`：fallocate 分支条件 `__UCLIBC__` 扩为 `!__LITEOS__ && !__GLIBC__`（musl 无 fallocate 声明/宏），inline 改 static inline
2. `module/recordmng/src/ss_recordmng.c`：MMZ 缓冲分支包 `#if CONFIG_RECMNG_SUPPORT_MMZ`（默认关闭，ThumbCam 仅用 OS 缓冲，消除 ss_mpi_sys_mmz 依赖）
3. `module/recordmng/src/recordmng_source.c`：数据源重写——源码默认从媒体通道取流，改为消费工程 CircleQueue（`CQAdapter_AddUserEx` 订阅，feed 线程按 `CQ_FRAME_TYPE_VIDEO/AUDIO` 分流送 recorder_pro）；音轨源句柄 `audioTrackSrc` 用 `__atomic_store_n/load_n` 跨线程传递；新增 `RECMNG_StartAudioSrc/StopAudioSrc` 登记接口
4. `module/recordmng/src/recordmng_muxer_mp4.c`：`OT_TRACK_AUDIO_CODEC_G711MU` → `OT_MP4_CODEC_ID_G711_U`（QuickTime ulaw box；注意 G711MU 枚举值 = 0，白名单校验按原生值放行）
5. 配套（SystemCtrl 模块）：`rec_ctrl.c` 的 `rec_get_audio_info_cb` 填 G711U 属性（8000Hz/mono/320 点/8bit），`rec_start/stop_aenc_cb` 返回成功（编码由 XrsSdk 常开，不由 recorder_pro 触发）
6. `middleware/common/ot_type.h`：删除 `#include "autoconf.h"`（原 SDK 配置头，252 行；实际生效宏仅 6 个，全部由 makefile -D 提供）
7. `makefile`：Kconfig 等价宏 + EXCLUDE_SRCS 剔除 dcf 实现 + SDK 源宽容告警

## 已知限制
- G711U 音轨以 QuickTime `ulaw` box 封装（MP4 ISO 无 G.711 定义）：ffplay/VLC 可播，浏览器/部分系统播放器不识别，属格式生态限制
- AAC 编码器真机不可用（SDK 枚举存在但编码不出流）；回退 AAC 时需改三处：XrsSdk codec/帧长、`rec_get_audio_info_cb` 属性、`recordmng_muxer_mp4.c` codecID 映射
- TS 封装格式未启用（Kconfig 关闭，未链 ts 库）
- DCF 命名规则未编译（choice 二选一，选 DTCF）
- `SS_LOG_Print`（module/log）直出 stdout，正式发布前需评估收敛到 LogManager
- fstool/exfattool 内部使用 execlp 调外部命令，真机需确认依赖的外部工具在固件内
- 真机验证项：G711U 音轨 recstart/recstop 后 ffplay 播放确认有声音、音画同步；SD 插拔事件、格式化、断电修复

## 测试要点
- 宿主：无（依赖真机环境）；试链接记录见 doc/ThumbCam录像模块移植HiXuanyuan-SDK适配方案.md
- 真机：SD 插拔 → SS_STORAGEMNG 事件；格式化；录像任务全生命周期（视频+音频轨）；断电文件修复
