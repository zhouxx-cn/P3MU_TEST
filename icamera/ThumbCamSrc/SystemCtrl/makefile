#!/usr/bin/make -f
# =============================================================================
#    1) xrscam.c 使用 extern "C" 包裹 C 头，gcc 无法编译，须按 C++ 编译
#       （下方显式规则优先于 common.mak 的 %.c 模式规则）
#    2) 差异配置写在 include 之后（RtspDebug 条件依赖 profile 的
#       SUPPORT_RTSP_DEBUG，须等 common.mak 引入 profile 后再判断）
# =============================================================================

include ../common.mak

# 头文件补充
INCPATH += -I../RShell -I../ThumbCamDemo
ifeq ($(SUPPORT_RTSP_DEBUG),yes)
INCPATH += -I../RtspDebug
endif

# xrscam.c 须按 C++ 编译（显式规则优先于 common.mak 的 %.c 模式规则）
$(RELEASE_DIR)/xrscam.o: xrscam.c | $(RELEASE_DIR)
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(RFLAGS) $(INCPATH)
