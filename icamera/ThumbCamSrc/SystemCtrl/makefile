#!/usr/bin/make -f
# =============================================================================
#    1) xrscam.c 使用 extern "C" 包裹 C 头，gcc 无法编译，须按 C++ 编译
#       （下方显式规则优先于 common.mak 的 %.c 模式规则）
#    2) 差异配置写在 include 之后（RtspDebug 条件依赖 profile 的
#       SUPPORT_RTSP_DEBUG，须等 common.mak 引入 profile 后再判断）
# =============================================================================

include ../common.mak

# 头文件补充
INCPATH += -I../RShell -I../SD -I../REC -I../mp4/ -I../Player

# HiXuanyuanSDK storagemng 门面（storage_ctrl.c）所需的 SDK 头链
# （ss_storagemng.h → ot_appcomm_ref_define/ss_fstool/ss_storage → ot_mw_type 等），
# middleware/ndk/stub 全子目录一并收齐，避免 SDK 头内部传递依赖逐个补 -I
INCPATH += $(addprefix -I,$(shell find ../HiXuanyuanSDK/middleware ../HiXuanyuanSDK/ndk ../HiXuanyuanSDK/stub -type d 2>/dev/null))
INCPATH += -I../HiXuanyuanSDK/module/storagemng/include \
           -I../HiXuanyuanSDK/module/recordmng/include \
           -I../HiXuanyuanSDK/module/filemng/include \
           -I../HiXuanyuanSDK/module/utils/include \
           -I../HiXuanyuanSDK/module/storage/include \
           -I../HiXuanyuanSDK/module/log/include

# rec_ctrl.c 所需：recordmng 头链（ss_recordmng.h → ot_mapi_*_arch_define → ot_common_sys.h
# 等 baseline MPP 原生头）+ 编码参数查询（xrs_video.h）；
# recordmng 头链依赖 Kconfig 等价宏（与 HiXuanyuanSDK/makefile 保持一致）
INCPATH += -I$(addprefix ../../../baseline/,$(BASELINE_SDK_INCLUDE))
INCPATH += -I$(addprefix ../../../baseline/,$(BASELINE_SDK_INCLUDE)/exp_inc)
INCPATH += -I../XrsSdk/include
CFLAGS += -DCONFIG_RECORDMNG_MP4=1 -DCONFIG_DTCF=1 -DCONFIG_FILEMNG_DTCF=1 -DCONFIG_SENSOR_CNT=1 -DCONFIG_MUXER=1 -DCONFIG_DEMUXER=1

# UI 接入
INCPATH += -I../UI/ui_main -I../UI/ui_video -I../UI/ui_common -I../OpenSource/lvgl
CFLAGS += -DLV_CONF_INCLUDE_SIMPLE
# LVGL 头文件存在未定义的 LV_USE_* 条件编译宏，与 UI 模块一致关闭 -Wundef
CFLAGS += -Wno-undef

ifeq ($(SUPPORT_RTSP_DEBUG),yes)
INCPATH += -I../RtspDebug
endif

# xrscam.c 须按 C++ 编译（显式规则优先于 common.mak 的 %.c 模式规则）
$(RELEASE_DIR)/xrscam.o: xrscam.c | $(RELEASE_DIR)
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(RFLAGS) $(INCPATH)
