#!/usr/bin/make -f
# =============================================================================
#  SystemCtrl/makefile  —  系统主控程序：链接生成 xrscam 可执行文件
#
#  复用 common.mak（工具链/产品宏 CFLAGS/头路径 INCPATH/对象收集/安装），
#  差异：产物不是静态库而是可执行文件 —— 自定义 link 规则，汇聚：
#    本仓库模块库(lib_${TYPE}-static/$(PRODUCT_TYPE)/*.a)
#    + 协议库(同级 a/ 目录) + 海思平台库 + 基线库
#
#  用法（由 ThumbCamSrc 顶层 makefile / build.sh 驱动）：
#     make -C SystemCtrl link     # 链接 xrscam
#     make -C SystemCtrl install  # 链接并安装到 framework 分区
#     make -C SystemCtrl clean    # 清理
# =============================================================================

all: link

include ../common.mak

# ---- 覆盖产物形态：可执行文件（common.mak 默认 lib<目录名>.a）----
BIN      := xrscam
SYMBOL   := symbol.xrscam
OBJCOPY  := $(CROSS_COMPILE_PREFIX)objcopy
INSTALL_DIR := ../../../framework/$(PRODUCT_TYPE)/partition/app/bin

# ---- 头文件补充（common.mak 已含各模块目录与 baseline misc/mbase/mauth/mavi/3rd/utils）----
INCPATH += -I../ThumbCamDemo -I../UI/ui_main -I../UI/ui_video -I../UI/ui_menu -I../UI/ui_input
INCPATH += -I../../../baseline/$(BASELINE_INC)/misp 
INCPATH += -I../../../baseline/$(BASELINE_INC)/tools
INCPATH += -I../../../baseline/$(BASELINE_INC)/humanTrack
INCPATH += -I../../../baseline/$(BASELINE_SDK_INCLUDE)
ifeq ($(SUPPORT_RTSP_DEBUG),yes)
INCPATH += -I../RtspDebug
endif

# 主程序包含大量遗留头文件，告警不作为错误
CFLAGS += -w

# ---- 库搜索路径（-L；common.mak 的 LIBDIR 是安装目录，勿混用）----
LIBPATHS  = -L../lib_${TYPE}-static/${PRODUCT_TYPE}
LIBPATHS += $(shell find ../lib_${TYPE}-static/${PRODUCT_TYPE}/a -type d 2>/dev/null | sed 's/^/-L/')
LIBPATHS += -L../../../baseline/$(BASELINE_SDK_LIB)
LIBPATHS += -L../../../baseline/$(BASELINE_LIB)

# ---- 静态库集合 ----
# 本仓库模块库（含 liblvgl.a）+ 协议库(lib_${TYPE}-static/$(PRODUCT_TYPE)/a 及子目录)
LIBS-static = $(shell find ../lib_${TYPE}-static/${PRODUCT_TYPE} -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)
# 海思平台库
LIBS-static += $(shell find ../../../baseline/${BASELINE_SDK_LIB} -maxdepth 1 -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)
# 基线库
LIBS-static += $(shell find ../../../baseline/${BASELINE_LIB} -maxdepth 1 -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)

# P3MU 不需要图像调试动态库
LIBS-dynamic :=

LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Xlinker -no-enum-size-warning
LDFLAGS += -lrt -lpthread -lm -ldl
ifeq ($(STATIC_LINK_STDC),yes)
LDFLAGS += -static-libstdc++
endif

link: $(RELEASE_TARGET)

# 头文件依赖（-MMD 生成）
-include $(RELEASE_DIR)/xrscam.d

# 主程序源码按 C++ 编译（xrscam.c 使用 extern "C" 包裹 C 头，gcc 无法编译）
$(RELEASE_DIR)/xrscam.o: xrscam.c | $(RELEASE_DIR)
	$(CXX) -c $< -o $@ $(RFLAGS) $(INCPATH)

$(RELEASE_TARGET): $(addprefix $(RELEASE_DIR)/,$(OBJECTS)) | $(RELEASE_DIR)
	$(CXX) -o $@ $^ -Wl,-Map=edvr.map $(INCPATH) $(LIBPATHS) $(LDFLAGS) \
	    -Wl,--start-group -Wl,-Bstatic $(LIBS-static) -Wl,-Bdynamic $(LIBS-dynamic) -Wl,--end-group
ifeq ($(DEBUG), true)
	$(OBJCOPY) --only-keep-debug $@ $(SYMBOL)
	$(OBJCOPY) --strip-debug --strip-unneeded $@
	$(OBJCOPY) --add-gnu-debuglink=$(SYMBOL) $@
else
	$(STRIP) $@
endif
	@ls -lh $@
	@md5sum $@
	@echo -e "\e[1;35mLink $(BIN) successful!\e[0m"

install: $(RELEASE_TARGET)
	@mkdir -p $(INSTALL_DIR)
	$(INSTALL) $(RELEASE_TARGET) $(INSTALL_DIR)/

# 对象/产物目录由 common.mak 的 clean:: 清理，这里只追加链接期副产物
clean::
	-rm -f edvr.map $(SYMBOL)
