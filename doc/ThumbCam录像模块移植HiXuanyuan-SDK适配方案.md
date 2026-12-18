# ThumbCamSrc 录像模块移植 HiXuanyuan SDK 适配方案（L2 定案）

> 状态：实施中（阶段 0/1/2/3 代码完成、全量构建链接通过；未完成：阶段 2/3 真机验证（recstart 产出 DTCF 命名 MP4 + filemng 索引/断电修复）、HSM/UI 接入）
> 范围：recordmng（源码移植 + 脱 mapi）、recorder\_pro、fileformat(mp4)、filemng、storagemng、dcf/dtcf、exfattool、fstool
> 依据版本：HiXuanyuanV100R003C00SPC010，ThumbCamSrc baseline P3MU V1.4.0（Hi3516CV610\_SDK\_V1.0.2.0）

***

## 0. 实施进度（2026-12-17 更新：阶段 3 代码完成）

> 阶段 3（filemng + dcf/dtcf 文件索引）关键定案与改动清单：
>
> - **filemng 门面**（SystemCtrl/filemng_ctrl.c/.h 新增）：SDK 三组件
>   storagemng（卡）/filemng（索引）/recordmng（录像）互不引用，由本门面缝合——
>   订阅 EVENTHUB_EV_SD_INSERT/REMOVE → 工作线程 PRT_TID_NAME("filemng_work")
>   串行执行 `GetFsInfo(算水位) → SS_FILEMNG_Init → SetDiskState(TRUE) →
>   CheckDiskSpace → SS_FILEMNG_Repair(断电修复,内部调 SS_MP4_RepairFile)`；
>   SD_REMOVE → SetDiskState(FALSE)。耗时编排放工作线程，hub 派发线程只做
>   非阻塞转发。RShell `filemng_ls`(列 DTCF 索引)/`filemng_repair`(手动修复)。
> - **命名权收归 filemng**：rec_ctrl getFilenameCb 由"日期命名 + mkdir -p"
>   改为 `filemng_ctrl_gen_rec_name → SS_FILEMNG_GenerateFileName(MP4,
>   DTCF_DIR_NORM_FRONT)`；落卡路径 <mnt>/norm/（demo CV610 同款 dirNames）。
>   SD 未就绪时 recstart 直接失败（不回退旧命名）。同名调用即完成断电修复
>   登记（.LastFileName 清单）+ 循环覆盖计数 recordingCnt++（AddFile/删除配对）。
> - **文件登记链**：订阅 OT_EVENT_RECMNG_FILE_END / MANUAL_SPLIT_FILE_END
>   （payload=完整路径）→ hub 异步回调 `SS_FILEMNG_AddFile`（ENOTMAIN/EEXIST
>   视为良性，demo 同款判定）；filemng 自身 8 个 OT_EVENT_FILEMNG_* 事件
>   （扫描/空间满/修复三态）订阅后日志留痕，业务事件翻译（SD_FULL→UI）留阶段 4。
> - **断电修复闭环**：rec_ctrl mp4Cfg.repairUnit 由 0 改 10MB（合法下限，
>   范围 [10M,500M]，4Mbps 约 20s 产出一份修复索引，写放大可接受）；
>   filemng repairCfg.enable=TRUE + isParseExtraMdat=TRUE（解析 mdat 尾部
>   残留帧提升修复率），topDirName=.thumbcam。Repair 覆盖面受 .LastFileName
>   上限 4 条约束（SDK 机制，仅保护最近 4 个文件）。
> - **循环覆盖配置**：warning 5% / guaranteed 8%（占卡容量，Init 时换算 MB），
>   满足 filemng spacemonitor 启用覆盖的条件（guaranteed >= warning 且 > 0），
>   覆盖动作要求 recordingCnt > 0（录像中）；sharePercent=0 / preAlloc=0。
> - **EXCLUDE_SRCS 失效 bug 修复（重要）**：common.mak 的
>   `SOURCES := $(filter-out $(EXCLUDE_SRCS),...)` 为**立即赋值**，模块在
>   include common.mak 之后再定义 EXCLUDE_SRCS 无效——此前
>   HiXuanyuanSDK/makefile 恰好写反（include 在 L17、EXCLUDE 在 L31），
>   导致 ss_filemng_dcf.o 与 ss_filemng_dtcf.o 同入一库（阶段 2 未爆雷是因
>   业务未引用 SS_FILEMNG_*，链接器未同时拉两个成员；阶段 3 引用后链接期
>   multiple definition 暴露）。已将 EXCLUDE_SRCS 前移至 include 之前并在
>   common.mak/makefile 双侧留注释；ar r 不删归档多余成员，旧库已删除重编，
>   ar t 确认 dcf 对象归零。
> - **挂载点单一事实源**：STORAGE_CTRL_DEV_PATH/MNT_PATH 从 storage_ctrl.c
>   上移到 storage_ctrl.h，filemng_ctrl 直接引用（此前 rec_ctrl 注释预告的
>   统一动作）。修复登记依赖挂载点与 repairCfg.rootPath 一致，本改动消除
>   三处字面量漂移风险。
> - 资源开销：新增 1 线程 filemng_work（默认栈，事件串行处理）；filemng
>   内部 spacemonitor 线程（FILEMNG_SPACEMONITOR_SpaceCheckThread，Init 时
>   自动创建）；无新增大 buffer。验证：make release + install 通过，
>   Link xrscam successful，edvr.map 零 undefined，ar t 无 filemng_dcf。
>   待真机：recstart 产出 <mnt>/norm/xxx.MP4 + filemng_ls 可见、
>   录制中断电重启后自动修复、写满卡循环覆盖删除最旧文件。

## 0.0 实施进度（2026-12-17 更新：阶段 2 代码完成）

> 阶段 2 关键定案与改动清单：
>
> - **数据源定案（用户确认）**：取流直接走 CircleQueue，不改从 XrsSdk 另建通路。
>   生产端 glue 已存在：`CircleQueue/CQAdapter.cpp` 的 `xrs_frame_to_cq` sink 在
>   `CQAdapter_Init` 中注册（`Xrs_Stream_RegisterSink`），xrssdk 组好 28 字节
>   PRIVATEFRAMEHEADER 帧头后整帧入队（COPY 模式），无需新增代码。
> - **recordmng_source.c 手术**（SDK 拷贝，1009→487 行）：删除 mapi VENC/AENC 回调
>   取流 7 函数与缩略图段；新增 `RECMNG_VideoFeedThread`（PRT_TID_NAME("recmng_feed")、
>   128KB 栈）：`CQAdapter_AddUserEx(ALL_CHANNEL, MAIN, START_LATEST_IDR)` →
>   `GetData` → 剥 28 字节帧头 → 单 slice `OT_REC_FRAME_DATA_S`（bKeyFrameFlag=MAIN_I、
>   u64TimeStamp=unix 微秒与官方 sample_muxer 同单位）→ `SS_REC_WriteData` →
>   `ReleaseData` 配对；`StartVideoSrc` 起线程、`StopVideoSrc` join 后 DeleteUser；
>   音频与缩略图源空实现（aencCnt=0 / thmType=NONE 不会被调）。接口签名不变。
> - **rec_ctrl 门面**（SystemCtrl/rec_ctrl.c/.h 新增）：`rec_ctrl_init` 注入 9 回调
>   MediaOps（getVideoInfoCb 从新增的 `Xrs_Video_GetEncParam` 快照填 OT_MEDIA_VideoInfo、
>   start/stopVencCb 空实现——编码启停归状态机；getFilenameCb 日期命名 +
>   mkdir -p）+ `SS_RECMNG_RegisterEvent`；`rec_task_start/stop` 构造 TaskAttr
>   （NORMAL/不分片/OS 缓冲 2000ms/MP4/vbuf 512KB/playFps=-1）→ CreateTask/StartTask/
>   StopTask(同步封口)/DestroyTask。RShell 命令 `recstart`/`recstop` 驱动验证。
> - **构建修复**：① SystemCtrl/makefile 补 recordmng 头链（baseline MPP include +
>   Kconfig 宏 + XrsSdk include）；② OT_RECMNG_MuxerCfg 访问路径为
>   `.muxerCfg.muxerCfg.mp4Cfg`（union 与成员同名）；③ **libmp4.a 遮蔽**：
>   `lib_Hi3516CV608-static/P3MU/` 根目录的旧 39KB libmp4.a（无 SS_MP4_* 符号）
>   按 -L 顺序遮蔽 hisdkaudio 真库 → 已改名 `libmp4_legacy.bak` 移出 find 收集；
>   ④ recordmng 补丁脚本写入时字符串字面量内 `\n` 被转真实换行，已修复（11 处）。
> - 验证：make release + install 通过，edvr.map 含 SS_RECMNG_*/SS_REC_WriteData/
>   CQAdapter_AddUserEx/Xrs_Video_GetEncParam，strings 含 recmng_feed。
>   待真机：recstart/recstop 产出可播 MP4、分片/拔卡/断电场景。

## 0.1 实施进度（2026-12-16）

| 阶段                | 状态    | 结果                                                                                                                                                                                            |
| ----------------- | ----- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 0 闭包验证            | ✅ 完成  | 试链接归零（ELF32 ARM）；securec=baseline 自带；filemng `<fs/fs.h>` 为 `__LITEOS__` 分支 linux 不走（风险 #4 消除）；完整闭包还发现 storage 组件（SS\_STORAGE\_\* + C++ FSM）为 storagemng 硬依赖，一并移植                              |
| 1 eventhub        | ✅ 完成  | `eventhub/eventhub_shim.c`（SS\_EVTHUB\_\*→自有 hub，ID 0x1000xxxx 值域透传不冲突）+ `EVENTHUB_MAX_EVENTS` 64→128；全量构建通过                                                                                  |
| 1 SDK 落地          | ✅ 完成  | 新模块 `ThumbCamSrc/HiXuanyuanSDK/`（源码随编 + 预编译库 + sdk\_compat 头镜像），xrscam 全量链接通过，librecorder\_pro/libmp4 成员进 edvr.map                                                                            |
| 1 storagemng 业务接入 | ✅ 完成  | `SystemCtrl/storage_ctrl.c`：SD 检测/挂载（SDK 自动）+ 事件桥（SDK 0x14 域 9 事件 → EVENTHUB\_EV\_SD\_INSERT/REMOVE/ERROR）+ RShell `sdformat` 命令；`__HI3516CV610__` 宏补位使探测走 /proc/mmc 分支；MODS 补挂 HiXuanyuanSDK |
| 2 recordmng 对接    | ✅ 代码完成 | rec_ctrl + recordmng_source 脱 mapi + CircleQueue 取流；构建链接通过；**真机验证通过（recstart/recstop 产出 MP4）**；详见 0.0 节                                                                                   |
| 3 filemng 接入      | ✅ 代码完成 | filemng_ctrl 门面 + DTCF 命名 + FILE_END 登记 + 断电修复 + 循环覆盖；EXCLUDE_SRCS 失效 bug 修复；构建链接通过；**待真机验证**；详见 0 节                                                                              |
| 4-5               | ⬜ 未开始 | 阶段 4 HSM/UI 业务接入、阶段 5 测试验收，见下文阶段定义                                                                                                                                                           |

阶段 1 补充实测（2026-12-16 第二批）：

1. **SDK 事件 ID 实测为 0x14xxxxxx**（BASE 0x10000000 | OT\_SUBSYSTEM\_REF=4<<20），此前文档写的 0x10 域有误，events.h 注释已修正。
2. **顶层 MODS 必须挂 HiXuanyuanSDK**：只靠链接 find 收集 .a 而不进编译循环，clean 后无人重编，会链到旧对象（已踩坑：stg\_devinfo 曾以无宏旧版链接，走了 /proc/mci/mci\_info 错误分支）。
3. storage 组件探测分支宏是全大写 `__HI3516CV610__`（工程自有宏 `-D__Hi3516CV608__` 大小写不同不匹配），已在 HiXuanyuanSDK/makefile 补 `-D__HI3516CV610__`；生效后 stg\_devinfo 的 MCI 专用 static 函数变 unused，模块级补 `-Wno-unused-function`。
4. SD 卡板级默认：`/dev/mmcblk0p1` + /tmp/app/disk/mmcblk0p1 + MCI0（真机首测核对分区节点名）。

阶段 0 新增结论（试链接实测）：

1. **SDK 源码需带 3 个补丁**（已在 HiXuanyuanSDK 落地，升级需重放，详见模块 README）：dtcf 的 musl fallocate 分支扩展；ss\_recordmng.c MMZ 分支宏裁剪（`ss_mpi_sys_mmz_alloc_cached/free` 在 MMZ 分支实际被调用，OS 缓冲模式可完全绕开）；makefile Kconfig 等价宏。
2. **DCF/DTCF 是 Kconfig choice 二选一**（文件管理规则），选 DTCF 剔除 ss\_filemng\_dcf.c，否则 SS\_FILEMNG\_\* 符号重复定义。
3. recordmng 的媒体依赖是 `SS_RECMNG_Init(const OT_RECMNG_MediaOps *mediaOps)` 注入的 9 回调 ops 表（getVideoInfo/startVenc/stopVenc + 音频 + 私有数据）——阶段 2 的 XrsSdk 对接面比预期更干净。
4. mapi 实际调用面：除 4 个回调注册外，`ss_mpi_sys_mmz_*` 在 MMZ 分支被调用（已裁剪）。脱 mapi 最终面 = XrsSdk 转发 4 个注册回调，零 ss\_mpi 依赖。
5. `SS_LOG_Print` 实现在 SDK 源码 `source/component/log`（已随编）；MediaLogPrintf 由 libfileformat.a 自带。

***

## 1. 结论先行

1. **路线定案 L2**：recordmng 以源码随工程编译，重写 `recordmng_source.c` 脱掉 mapi。实测 mapi 耦合面极小：全部源码仅 `recordmng_source.c`（11 处）与 `ss_recordmng.c`（2 处）引用，实际调用的 mapi 函数**只有 4 个**（`SS_MAPI_VENC/AENC_(Un)RegisterCallback`），`ss_mpi_sys.h` 只有 include 无调用。脱 mapi 的改造收敛为"VENC/AENC 回调注册改道 XrsSdk"一件事。
2. **存储栈全量移植成立**：recorder\_pro、mp4、dcf、dtcf、exfattool、fstool、eventhub 及 common 五件套（log/mbuffer/msghandler/ottimer/uproc）**全部有 hi3516cv610/gcc\_musl ARM32 预编译库**，与 ThumbCam 工具链完全匹配；filemng/storagemng/recordmng 纯源码随工程编。
3. **预编译库零硬件耦合**（`nm -u` 核验）：librecorder\_pro.a 不依赖任何 ss\_mpi/mapi/mmz；libmp4.a 仅依赖 libc/pthread/securec/日志。
4. **eventhub 统一到自有 eventhub（已定）**：两套 API 1:1 同构（`SS_EVTHUB_Publish`↔`eventhub_publish`，`OT_EVENT_S` 与 `eventhub_event_t` 逐字段对应，回调签名一致，同血统），且待移植组件只用到 `Register + Publish` 两个接口——写一个 ~200 行 shim 把 `SS_EVTHUB_*` 翻译到自有 eventhub，**不链 libeventhub.a**。决定性理由：libeventhub.a 是预编译库不可修，它就是自有版修复前的形态（payload 不钳制/重复 init 摧毁 hub/世代号归零等已修缺陷大概率同在）；统一后 SDK 组件事件也享受已审计的保护，且单队列单线程单点追踪。
5. 最大剩余风险是**一次试编译/试链接**（阶段 0）：common 五件套闭包 + securec 实现 + filemng 的 2 个可疑系统头。

***

## 2. 现状梳理

### 2.1 ThumbCamSrc 侧（移植落点）

| 现状   | 位置                                 | 说明                                                                                  |
| ---- | ---------------------------------- | ----------------------------------------------------------------------------------- |
| 媒体通路 | `icamera/ThumbCamSrc/XrsSdk/`      | VI/VPSS/VENC 直调 MPP（`hi_mpi_*`），已有 `Xrs_Video_StartEncode/StopEncode`、JPEG 抓拍、子码流取帧 |
| 录像控制 | `StateMachine/hsm_states_record.c` | REC 叶子 ENTRY/EXIT 直调 `Xrs_Video_Start/StopEncode`，**只起停编码，无文件封装、无写卡**               |
| 事件   | `eventhub/eventhub_events.h`       | 已定义 `EVENTHUB_EV_MEDIA_REC_START/STOP/SEGMENT_DONE`（带文件信息负载），SEGMENT\_DONE 目前无人投递   |
| 拍照   | photo 叶子 → XrsSdk snapshot         | `MSG_PHOTO_DONE` 无人投递（已知悬空点）                                                        |
| 存储   | 无 SD 挂载/盘符/容量管理                    | PUB/NET 均无磁盘模块                                                                      |
| 回放   | `PLAYBACK` 状态占位                    | 无播放器（liteplayer 有 CV610 预编译，三期评估）                                                   |
| 构建链接 | `makefile` L52-65                  | 自动收集 `lib_Hi3516CV608-static/P3MU/*.a` + baseline 全部 `.a`，新库丢目录即可链入                 |

### 2.2 移植来源全景（HiXuanyuan）

```
HiXuanyuanV100R003C00SPC010/
├── source/camera/component/          # 应用层组件（纯源码，随工程交叉编译）
│   ├── recordmng/   344K  录像任务管理【源码移植 + 脱 mapi】
│   ├── filemng/     212K  DCF 文件索引（命名/分组/搜索/删除/修复）【源码移植】
│   ├── storagemng/   48K  存储设备状态/容量/插拔/格式化【源码移植】
│   └── utils/            ss_appcomm_util / ss_sync / ss_du【源码移植（被依赖）】
├── platform/middleware/component/    # 中间件（全部有 hi3516cv610/gcc_musl ARM32 预编译库）
│   ├── recorder_pro/  1.7M  librecorder_pro.a  录制引擎 SS_REC_*
│   ├── fileformat/mp4/      libmp4.a          MP4 封装 SS_MP4_*
│   ├── dcf/                 libdcf_{core,impl,wrapper}.a  DCF 索引
│   ├── dtcf/                libdtcf.a         缩略图 DCF 索引
│   ├── exfattool/           libexfat.a        exFAT 检修
│   ├── fstool/              libfstool.a       FAT/exFAT 格式化/check
│   └── eventhub/            libeventhub.a     SS_EVTHUB_*（SDK 组件内部事件）
├── platform/middleware/common/       # 工具库（同样有 CV610 预编译）
│   ├── log(SS_LOG) / mbuffer(SS_RBUF) / msghandler / ottimer(SS_TIMER) / uproc(SS_UPROC)
├── platform/middleware/ndk/   4.1M   mapi 层【不移植】
└── platform/securec/include           securec 头（实现来源待阶段 0 核实）
```

### 2.3 recordmng 分层与依赖链（源自 SDK recordmng\_module\_analysis.md，已核实）

```
SS_RECMNG_* (recordmng, 源码随工程编)
   ├→ SS_REC_*   (librecorder_pro.a, 预编译)  环形缓冲/分片/写文件调度
   │     ├→ SS_RBUF/SS_TIMER/SS_UPROC/SS_LOG (common 五件套, 预编译)
   │     └→ MP4_PROC_* (经 ops 函数表回调 → libmp4.a)
   ├→ ss_mapi_venc/aenc  ←【唯一硬件耦合点，本次脱掉】
   │     实际仅 4 个函数：SS_MAPI_VENC_(Un)RegisterCallback / SS_MAPI_AENC_(Un)registerCallback
   ├→ SS_EVTHUB_* (经 eventhub_shim 转发到自有 eventhub，不链 libeventhub.a)
   └→ securec / ss_appcomm_util (source/camera/component/utils, 源码)
```

### 2.4 关键核验结果（本次实测）

| 项                                    | 结果                                                                                                                                                                    |
| ------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| recordmng 的 mapi 调用                  | 仅 4 个回调注册函数（VENC/AENC Register/UnRegister），`ss_mpi` 仅 include 零调用                                                                                                     |
| `librecorder_pro.a`(cv610/gcc\_musl) | ELF32 ARM；未定义符号仅 SS\_RBUF/SS\_TIMER/SS\_UPROC/SS\_LOG + libc/pthread/securec                                                                                          |
| `libmp4.a`(cv610/gcc\_musl)          | 未定义符号仅 libc/pthread/securec/MediaLogPrintf/C++ runtime（`-static-libstdc++` 工程已带）                                                                                      |
| common 五件套                           | 全部有 hi3516cv610 预编译库                                                                                                                                                  |
| dcf 库形态                              | libdcf\_core.a + libdcf\_impl.a + libdcf\_wrapper.a 三个归档，链接顺序阶段 0 试出                                                                                                  |
| filemng 对 mp4 依赖                     | 仅 5 处（Create/Destroy/GetFileInfo/RepairFile），libmp4.a 已覆盖；`ss_ts_demuxer.h` 仅 include 无调用（可裁）                                                                         |
| storagemng                           | 极干净，仅依赖 securec/ss\_appcomm\_util/SS\_EVTHUB/ss\_exfat/ss\_fstool                                                                                                     |
| eventhub 同构性                         | API 1:1（13 个函数一一对应）、`OT_EVENT_S`↔`eventhub_event_t` 逐字段同构（arg1/arg2/result/create\_time/payload\[512]）、回调签名 `(event, argv)` 一致；待移植组件仅用 `Register+Publish`，发布失败仅打日志不致命 |
| ThumbCam MPP                         | baseline 为 `hi_mpi_*`，与 HiXuanyuan NDK 的 `ss_mpi_*` 存在命名断层——脱 mapi 后不再触雷                                                                                              |

***

## 3. 移植清单

### 3.1 预编译直链（放入 `ThumbCamSrc/lib_Hi3516CV608-static/P3MU/` 或独立 SDK 库目录）

| 库                           | 提供                                   | 备注                                     |
| --------------------------- | ------------------------------------ | -------------------------------------- |
| librecorder\_pro.a          | SS\_REC\_\*                          | 录制引擎                                   |
| libmp4.a                    | SS\_MP4\_\* / MP4\_PROC\_\*          | C++ 编译，需 -static-libstdc++（已有）         |
| libdcf\_core/impl/wrapper.a | DCF\_\*                              | 三归档，链接顺序阶段 0 确认                        |
| libdtcf.a                   | DTCF\_\*                             | securec 字符串函数依赖                        |
| libexfat.a                  | EXFAT\_/SS\_EXFAT\_\*                | exFAT 检修                               |
| libfstool.a                 | FSTOOL\_/SS\_FSTOOL\_\*              | 格式化/check，内部 execlp 外部命令               |
| ~~libeventhub.a~~           | ~~SS\_EVTHUB\_\*~~                   | **不链**：以 eventhub\_shim（自有源码）代替，见 §4.3 |
| common 五件套                  | SS\_LOG/SS\_RBUF/SS\_TIMER/SS\_UPROC | msghandler 视闭包取舍                       |

### 3.2 源码随工程编译（各建 ThumbCamSrc 模块目录，加 makefile 挂入顶层 MODS）

| 模块                   | 源路径                                  | 改造内容                                                                  |
| -------------------- | ------------------------------------ | --------------------------------------------------------------------- |
| recordmng            | `source/camera/component/recordmng`  | **脱 mapi**（见 §4.1-4.2）；Kconfig 选 MP4 关 TS（TS 依赖 DTCF 之外还拉 ts 库，首期用不到） |
| eventhub\_shim       | 新增（recordmng 模块内或独立小模块）              | `SS_EVTHUB_*` → 自有 eventhub 翻译层，见 §4.3                                |
| filemng              | `source/camera/component/filemng`    | 裁 `ss_ts_demuxer` 引用；核实 `<fs/fs.h>`/`<linux/msdos_fs.h>` 的 linux 分支编译 |
| storagemng           | `source/camera/component/storagemng` | 基本零改动                                                                 |
| utils(appcomm\_util) | `source/camera/component/utils`      | 只取 ss\_appcomm\_util.c（ss\_du/ss\_sync 视闭包）                           |
| securec              | `platform/securec` 或 baseline MPP    | 阶段 0 确认实现来源后定                                                         |

### 3.3 不移植

NDK mapi/mediaserver、media 组件、photomng（抓拍走现有 XrsSdk snapshot + filemng AddFile 登记）、liteplayer（三期）、ts/exif/dng/heif 等非 mp4 封装库（Kconfig 关闭，不链接）。

***

## 4. recordmng 脱 mapi 改造点（唯一源码手术）

### 4.1 现状

`recordmng_source.c` 的 `RECMNG_Start/StopVideoSrc`（及 AENC 同族）通过 `SS_MAPI_VENC_RegisterCallback(vencChn, cb)` 挂帧回调，回调内 `RECMNG_ProcVencData` 解析 `OT_MAPI_VENC_DataAttr` 组装 `OT_REC_FRAME_DATA_S` 后 `SS_REC_WriteData`。`ss_recordmng.c` 另有 2 处引用（GetVideoInfo 伴随调用，改造时顺带处理）。

### 4.2 改造方案（新增一个适配翻译单元，不散改 SDK 代码）

1. 新增 `recordmng_source_thumbcam.c`（或直接在 recordmng 目录加 `mapi_stub.c`，二选一，评审时定）：
   - `SS_MAPI_VENC_RegisterCallback/UnRegisterCallback`、`SS_MAPI_AENC_(Un)registerCallback` 四个符号改为**转发 XrsSdk**：XrsSdk 新增 `Xrs_Video_RegisterMainStreamCb(channel, cb, user)`（VENC 帧回调注册，参照现有子码流取帧通路，不动轮询路径）。
   - 帧结构翻译：XrsSdk 回调给出的是 `hi_venc` 数据包，需按 `OT_MAPI_VENC_DataAttr` 布局填充（字段对齐以 `ndk/code/include/ss_mapi_venc.h` + `ot_mapi_venc_define.h` 为准，`RECMNG_ProcVencData` 逻辑零改动）。
2. XrsSdk 侧改动收敛为一个文件（如 `xrs_video.c` 加注册表 + 帧派发），主码流 VENC 帧到时同时派发给 RecMng 回调。
3. AENC 首期无音频可注册空实现（返回成功），保留接口面。
4. Kconfig/条件编译：`CONFIG_RECORDMNG_MP4=y`、`CONFIG_RECORDMNG_TS=n`、异步停止按需。
5. SDK 源码改动控制在：recordmng 目录内 ±1 个新增文件 + Makefile 头文件路径调整，**其余文件零改动**，升级可合。

### 4.3 eventhub 统一方案（shim 转发，不链 libeventhub.a）

**决定**：全工程只保留自有 `eventhub`（已审计修复版：payload 钳制、幂等 init、世代号防复用），SDK 组件经 shim 接入。

**依据（已实测）**：

1. 两套 API 1:1 同构，`OT_EVENT_S` 与 `eventhub_event_t` 逐字段对应（`EventID/arg1/arg2/s32Result/u64CreateTime/aszPayload[512]` ↔ `event_id/arg1/arg2/result/create_time_ms/payload_len+payload[512]`），回调签名一致。
2. 待移植组件（recordmng/storagemng/filemng）**只用 `SS_EVTHUB_Register` + `SS_EVTHUB_Publish`**，无人 CreateSubscriber/Subscribe、无同步回调牵扯；Publish 失败组件侧只打日志不致命（ss\_storagemng.c L336 实证）。
3. 决定性理由：libeventhub.a 预编译不可修，其缺陷类与自有版修复前一致，而 recordmng 的录像/分片事件恰是业务关键路径，不能跑在不可修的 hub 上。

**shim 实现（eventhub\_shim.c，\~200 行）**：

- `SS_EVTHUB_Init/Deinit` → `eventhub_app_init/deinit`（幂等语义已具备）；
- `SS_EVTHUB_Register/UnRegister` → `eventhub_register_event/unregister_event`；
- `SS_EVTHUB_Publish`：`OT_EVENT_S` → `eventhub_event_t` 字段搬运，`payload_len=EVENTHUB_PAYLOAD_MAX` 全量拷贝（SDK 无长度字段，消费方按事件语义自取），`eventhub_publish`；
- 其余 8 个 API（CreateSubscriber 等）同样实现为直译，虽然当前无人引用，防后续 SDK 升级引用缺符号。
- 事件 ID 策略：SDK `OT_EVENT_ID` 值域阶段 2 核实；与自有 `module<<24` 编号不冲突则直通，冲突则在 shim 内做静态映射表（SDK ID → `EVENTHUB_EVENT_ID(0x0A, n)` SDK 专属域）。
- **配套改动**：`EVENTHUB_MAX_EVENTS` 64 → 128（现有 62/64 已接近上限，SDK 组件需再登记约 10\~20 个事件；自家代码单行改动，索引为线性扫描非按 ID 寻址，扩容安全）。

**收益**：单队列单派发线程（省一个线程 + 一份 32×事件队列内存）、事件历史/水位一处可查、SDK 组件异常发布也受 payload 钳制保护；相比"双 hub + 桥接"还省一个转发订阅者和一次跨 hub 拷贝。

***

## 5. 分阶段适配步骤

### 阶段 0：闭包验证（空 demo，消除全部链接风险）

1. 临时目录 `RecLinkTest/`：main 调 `SS_RECMNG_Init → SS_REC_Create → SS_MP4_Create` 序列（参考 SDK sample）。
2. 链入 §3.1 全部预编译库 + recordmng/utils 源码 + securec 实现，工具链 `arm-v01c02s020-linux-musleabi-gcc`，直到零未定义符号。
3. 真机空跑 init/deinit；顺手验证 dcf 三归档链接顺序、`libfstool.a` 的 `execlp` 外部命令依赖（确认其调用的外部工具是否在固件里，缺则补）。
4. filemng 源码试编译（`<fs/fs.h>` 分支问题在此暴露）。
5. **通过标准**：零未定义符号 + 真机 init/deinit 不崩 + filemng 编译通过。

### 阶段 1：存储栈先行（SD 管理落地，录像还没接就能用）

1. 先落 eventhub\_shim（§4.3）+ `EVENTHUB_MAX_EVENTS` 扩容，为所有 SDK 组件的事件通路铺底。
2. 移植 storagemng：挂载状态/容量查询/格式化（走 fstool）/插拔事件（经 shim 直入自有 eventhub，业务侧按 `EVENTHUB_EV_*` 订阅；新增事件前先算扩容后的事件表水位）。
3. 接入 HSM：SD 插拔/写保护事件进状态机（对接现有 SD\_REMOVE 语义）；格式化命令走 RShell 调试口验证。
4. RecMng 未上之前，拍照落盘即可借用 storagemng 的容量与挂载判断。

### 阶段 2：recordmng 源码移植 + 脱 mapi（§4 手术）

> **2026-12-17 架构修订（用户决策）**：数据源由"XrsSdk 主码流回调"改为 **CircleQueue 取流**，
> 依据：CircleQueue README 明确"用于拇指相机项目的录像取流"，起始策略
> （START_LATEST_IDR / START_IDR_BEFORE_OFFSET 预录）与引用计数均为录像设计；
> 实测 XrsSdk 分发口 `Xrs_Stream_RegisterSink` 现成（零源码改动），断点仅在
> "sink 无人注册 + AddFrame 无人调用"两处。修订后改动面更小：
> XrsSdk 零改动、HSM 零改动，手术集中于生产端 glue 与 recordmng_source 数据源。

1. **生产端 glue（新增 `SystemCtrl/cq_bridge.c`）**：
   - `Xrs_Stream_RegisterSink` 注册 sink 回调（基线取流线程上下文、持锁、须快速返回）；
   - 回调内仅做 `CQAdapter_AddFrame`（内部强制拷贝入队）——禁止在此喂 SS_REC_WriteData
     （持锁上下文 + 规范 7 回调禁阻塞）；
   - sink 的 s32FrameType 直接透传（stream 层已判 I 帧），录像依赖它定位起始帧。
2. **recordmng 数据源手术（`HiXuanyuanSDK/src/recordmng/src/recordmng_source.c`，SDK 源码补丁清单 +1）**：
   - `RECMNG_StartVideoSrc`：不再 `SS_MAPI_VENC_RegisterCallback`，改为启动取流线程
     （`PRT_TID_NAME` 命名如 `recmng_feed`）：`CQAdapter_AddUserEx(LATEST_IDR 或
     IDR_BEFORE_OFFSET+预录偏移)` → 循环 `GetData` → 解析 PRIVATEFRAMEHEADER 取裸流 →
     组装 `OT_REC_FRAME_DATA_S`（复用 RECMNG_ProcVencData 的关键帧判定/插帧逻辑）→
     `SS_REC_WriteData` → `ReleaseData`；
   - `RECMNG_StopVideoSrc`：停线程 + `CQAdapter_DeleteUser`（严格配对）；
   - `ss_recordmng.c` 的 2 处 mapi 引用一并处理。
3. **MediaOps 9 回调注入（`SS_RECMNG_Init(&ops)`）**：
   - `getVideoInfoCb`：从 XrsSdk 读编码参数（分辨率/码率/GOP/帧率/codec）；
   - `startVencCb/stopVencCb`：转发 `Xrs_Video_Start/StopEncode`（与状态机同一入口，幂等）；
   - 音频/私有数据首期空实现返回成功。
4. Kconfig/条件编译：`CONFIG_RECORDMNG_MP4=y`、`CONFIG_RECORDMNG_TS=n`、异步停止按需。
5. SDK 源码改动控制在：recordmng 目录内数据源重写 + Makefile 头文件路径调整，其余文件零改动。

### 阶段 3：filemng + dcf/dtcf（文件索引）【✅ 代码完成，见 0 节实施记录；待真机验证】

1. filemng 源码移植（含 repairer/spacemonitor/marker 子单元），链 dcf/dtcf。
2. `SS_FILEMNG_SetDiskState → GenerateFileName → AddFile` 串起来：录像文件由 filemng 命名与登记，循环删除走 `SS_FILEMNG_DelGrps*`。
3. 断电恢复：上电 `SS_FILEMNG_Repair` + libmp4 `SS_MP4_RepairFile`（filemng 内置调用）。

### 阶段 4：业务接入（HSM/UI）

1. `rec_group` 叶子 ENTRY/EXIT 改调 SS\_RECMNG 门面（thumbcam 侧包一层 `recmng_task_start/stop`，SS\_ 前缀不外泄到状态机）。
2. SS\_RECMNG\_RegisterEvent 回调 → 转自有 eventhub `EVENTHUB_EV_MEDIA_REC_START/STOP/SEGMENT_DONE`（补上 SEGMENT\_DONE 无人投递的洞）；缩略图回调 → JPEG 落盘 + `SS_FILEMNG_AddFile` + dtcf 登记，为回放缩略图墙铺路。
3. 拍照顺手修：snapshot 落盘后投 `MSG_PHOTO_DONE`。
4. `ui_cam.c` 消费验证（红点/计时/角标既有逻辑不动）。

### 阶段 5：测试验收

- 宿主机：recordmng/filemng 单测（假帧、假文件树）。
- 真机回归：三形态起停、分片边界、循环覆盖、拔卡 STOP 路径、SD 格式化、断电保护与上电修复、长时间录像内存水位、dtcf 缩略图完整性。
- 每阶段 `make release install PRODUCT_TYPE=P3MU` 看 `Link xrscam successful`；新加 .a 后 `ar t` 排查旧成员残留。

***

## 6. 资源开销预估

| 项    | 估算                                                                                                                 |
| ---- | ------------------------------------------------------------------------------------------------------------------ |
| ROM  | 预编译库链接后 +2\~3.5MB（recorder\_pro+mp4+dcf/dtcf+fstool/exfat+五件套，strip 后实测为准）；filemng/storagemng/recordmng 源码 \~200KB |
| RAM  | recorder\_pro 环形缓冲为主（按码率 × 预录秒数，估 10\~15MB 起步）；dcf 数据库随文件数增长；**128M spinand 板上必须显式收敛并压测**                          |
| 线程   | recordmng 异步销毁线程（可选）+ recorder\_pro 内部线程（读头确认）+ storagemng 监控（若有）；喂帧走 VENC 回调不新建线程                                 |
| 磁盘   | DCF 数据库 + dtcf 缩略图索引文件                                                                                             |
| 自写代码 | 脱 mapi 适配 \~300 行 + XrsSdk 回调 \~100 行 + eventhub 桥 \~100 行                                                         |

***

## 7. 架构意见（对 ThumbCam 现状）

1. **HSM 状态回调直调媒体层借本次收口**：REC 叶子 ENTRY/EXIT 改调 recmng 门面，状态机只管语义；硬件启停/文件/事件在门面内结算（原审计 P2#7 一并了结）。
2. **事件单一出口（已定案统一）**：全工程唯一 eventhub = 自有审计版；SDK 组件经 eventhub\_shim 接入，SDK 事件 ID 划独立域（0x0A）与业务事件空间隔离，StateMachine/UI 只见 `EVENTHUB_EV_*` 语义，不感知 SS\_ 体系。
3. **媒体数据模型统一为回调注册**：主码流走回调（本次新增），子码流轮询是历史遗留可接受，不再新增轮询线程。
4. **SEGMENT\_DONE / MSG\_PHOTO\_DONE 悬空同病一次补齐**：事件定义先行、生产者缺位，阶段 4 一并解决。
5. **回放不自研**：PLAYBACK 三期评估 liteplayer（有 CV610 预编译），demux 直接对接本方案产出的 MP4+dtcf 索引。
6. **格式化命令不走 shell**：storagemng 已提供库级格式化（fstool），禁止业务用 `system("mkfs...")`，符合项目命令执行规范。

***

## 8. 风险点与待验证清单（人工评审关注）

| #  | 风险                                                                                      | 等级 | 缓解                                       |
| -- | --------------------------------------------------------------------------------------- | -- | ---------------------------------------- |
| 1  | securec 实现（memcpy\_s/memset\_s/strncpy\_s）来源：baseline MPP 是否自带，否则从 SDK/开源 securec 补翻译单元 | P0 | 阶段 0                                     |
| 2  | dcf 三归档链接顺序 + 是否有静态库间循环依赖                                                               | P0 | 阶段 0 试链                                  |
| 3  | libfstool/libexfat 内部 `execlp` 依赖的外部命令是否在固件内                                            | P0 | 阶段 0 真机确认，缺则随固件打包                        |
| 4  | filemng `<fs/fs.h>`（疑似 liteos 分支）与 `<linux/msdos_fs.h>`（VFAT ioctl）在 musl/linux 的编译     | P1 | 阶段 0 试编译；不行则条件编译裁掉 VFAT 时间戳特性            |
| 5  | libmp4 为 C++ 编译，musl 下静态 libstdc++ 异常表行为                                                | P1 | 工程已 -static-libstdc++；ffprobe 验证产物       |
| 6  | recorder\_pro 环形缓冲 + dcf 数据库在小内存板吃紧                                                     | P1 | cfg 显式收敛 + 真机水位压测                        |
| 7  | OT\_MAPI\_VENC\_DataAttr 帧结构翻译错误（脱 mapi 唯一技术点）                                          | P1 | 以 ndk 头为准逐字段对齐 + 宿主机假帧单测                 |
| 8  | recordmng 源码日志/命名与项目规范差异（printf、td\_ 类型等）                                               | P2 | 移植时统一过一遍 LogManager 门面，SDK 原始文件保持最小 diff |
| 9  | shim 的 OT\_EVENT\_S→eventhub\_event\_t 翻译遗漏（如 SDK 后续版本加字段）                              | P2 | shim 集中单文件 + 字段逐一注释；SDK 升级时 diff 头文件     |
| 10 | SDK 事件 ID 值域与自有 `module<<24` 编号冲突                                                       | P2 | 阶段 2 核实；冲突则 shim 静态映射到 0x0A SDK 专属域      |
| 11 | EVENTHUB\_MAX\_EVENTS 64→128 扩容后事件表内存放大（entry 含 512B 负载的历史槽）                            | P2 | 核实 entry 结构实际尺寸，必要时 history 深度同步收敛       |
| 9  | recordmng 内部线程数量/栈尺寸未知                                                                  | P2 | 读 ss\_recordmng.h 与代码确认，纳入 README 资源开销节  |

> 按规范声明：后续 AI 产出代码须经人工评审后方可入库。风险点、资源开销、需人工介入项已分别列于 §6、§8。
