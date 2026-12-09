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
