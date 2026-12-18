# HiXuanyuanSDK 模块：海思 HiXuanyuanV100R003C00SPC010 录像/存储栈移植集合
#  目录分层（详细映射见 README.md）：
#  module/         上层业务模块（可改源码，随编译入库）
#    recordmng     录像任务管理（SS_RECMNG_*）
#    filemng       文件索引管理（SS_FILEMNG_*，DTCF 命名规则）
#    storagemng    存储设备管理（SS_STORAGEMNG_*）
#    storage       存储底层（SS_STORAGE_*，含 C++ FSM）
#    utils         SDK 公共工具（ss_appcomm_util/ss_du/ss_sync）
#    log           SDK 日志出口（SS_LOG_Print，被 middleware/common/ss_log.h 声明）
#  middleware/     中间件（闭源预编译库 + 成对接口头；库副本安装到
#                  ../lib_Hi3516CV608-static/$(PRODUCT_TYPE)/hisdk/，由顶层
#                  链接 find 自动收集，升级 SDK 时两处同步替换）
#  ndk/            海思 NDK mapi 头最小闭包（仅保留工程实际引用链上的声明）
#  stub/           替身头（ss_mpi_* / ot_mapi_disp_arch：recordmng 被动 include 链
#                  引用、无调用，防未定义符号；与 baseline 头同名时以本目录优先）
# 事件接入：SDK 组件事件直接注册进 ThumbCam 自有 eventhub（eventhub_events.h/eventhub_app_init）；
# 删除 eventhub/eventhub_shim.c 与 middleware/eventhub/ss_eventhub.h，不链 SDK libeventhub.a

# ---- DCF/DTCF 二选一（SDK Kconfig choice 语义，头文件随 DTCF 配置）----
#  EXCLUDE_SRCS 必须在 include common.mak 之前定义：common.mak 的
#  SOURCES := $(filter-out $(EXCLUDE_SRCS),...) 为立即赋值，include 后再
#  定义无效（曾致 dcf/dtcf 两份实现同入一库，链接期 multiple definition）
EXCLUDE_SRCS := module/filemng/src/ss_filemng_dcf.c

include ../common.mak

# ---- Kconfig 等价宏（与 SDK Kconfig 选项对齐，勿随意增减）----
#  录像格式 choice：MP4=y / TS=n（TS 依赖 DTCF 且需额外链 ts 库，暂不启用）
#  文件管理规则 choice：DTCF=y / DCF=n（Kconfig choice 互斥，EXCLUDE_SRCS 剔除 dcf 实现）
#  CONFIG_FILEMNG_DTCF：filemng spacemonitor 的 DTCF 字段开关（与 CONFIG_DTCF 成对）
#  CONFIG_SENSOR_CNT=1：拇指相机单摄
CFLAGS += -DCONFIG_RECORDMNG_MP4=1 -DCONFIG_DTCF=1 -DCONFIG_FILEMNG_DTCF=1 -DCONFIG_SENSOR_CNT=1 -DCONFIG_MUXER=1 -DCONFIG_DEMUXER=1
# storage 组件按芯片全大写宏分支选 proc 探测节点（/proc/mmc{port}/status）：
# 工程自有宏为 -D__Hi3516CV608__（大小写不同不匹配），baseline 即 CV610 MPP，
# 此处补齐 __HI3516CV610__ 使 stg_devinfo/stg_fstool 走 CV610 分支
CFLAGS += -D__HI3516CV610__

# ---- SDK 头镜像与 baseline MPP 头（securec.h/ot_type.h 等取自 baseline 原生头）----
INCPATH += -I$(addprefix ../../../baseline/,$(BASELINE_SDK_INCLUDE))
INCPATH += -I$(addprefix ../../../baseline/,$(BASELINE_SDK_INCLUDE)/exp_inc)

# ---- recordmng 数据源适配（recordmng_source.c 消费 CircleQueue 码流）----
#  CQAdapter.h：循环缓冲取流接口；common_pub.h：PRIVATEFRAMEHEADER 帧头；global_macro.h：线程命名
INCPATH += -I../CircleQueue -I../PUB

# ---- SDK 源码非本工程风格，关闭不适用的严格告警（工程自身模块不受影响）----
# unused-function：CV610 分支宏生效后 stg_devinfo 的 MCI 专用 static 函数不再被调用（SDK 原生告警面）
CFLAGS += -Wno-undef -Wno-cast-qual -Wno-sign-compare -Wno-unused-variable -Wno-unused-but-set-variable \
          -Wno-unused-function
# CCFLAGS 在 common.mak 中追加且位于命令行尾部，须用 filter-out 移除（SDK 大量 (enum)func() 惯用法）
CCFLAGS := $(filter-out -Wbad-function-cast,$(CCFLAGS))
