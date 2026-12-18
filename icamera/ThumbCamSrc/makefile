#!/usr/bin/make -f
# =============================================================================
#  ThumbCamSrc 顶层构建
#    1) 确定要编译的功能模块（MODS），逐个 make -C <mod> 产出静态库
#       （每个模块 makefile 链接 common.mak，归档 lib<目录名>.a 安装到库目录）
#    2) 汇聚链接最终可执行程序 xrscam：
#       本仓库模块库(lib_${TYPE}-static/$(PRODUCT_TYPE)/*.a)
#       + 协议库(a/ 子目录) + 海思平台库 + 基线库
#
#  用法（build.sh a/d/c 即按此顺序驱动）：
#    make release PRODUCT_TYPE=P3MU   # 编各模块静态库并安装
#    make link    PRODUCT_TYPE=P3MU   # 链接 xrscam（需先 make release）
#    make install PRODUCT_TYPE=P3MU   # 链接并安装 xrscam 到 framework 分区
#    make clean   PRODUCT_TYPE=P3MU   # 清理各模块与链接产物（不含开源库，开源库只编一次）
# =============================================================================

include profile
include ../../baseline/baseline_version.mk

# ---- 功能模块清单 ----
# HiXuanyuanSDK：海思录像/存储栈移植集合（SDK 组件事件直接注册进自有 eventhub，
# 已不依赖 eventhub_shim；头链被 SystemCtrl/storage_ctrl 引用，须参与编译循环而非仅被链接 find 收集）
MODS := PUB Param RShell CircleQueue StateMachine XrsSdk UI eventhub HiXuanyuanSDK SystemCtrl NET

# 调试用 RTSP 服务
ifeq ($(SUPPORT_RTSP_DEBUG),yes)
MODS += RtspDebug
endif

# ---- 交叉工具链（平台映射须与 common.mak 保持一致；本文件只链接不编译）----
ifneq ($(findstring $(TYPE), Hi3516CV608 Hi3516CV610),)
CROSS_COMPILE_PREFIX=arm-v01c02s020-linux-musleabi-
endif
CXX=$(CROSS_COMPILE_PREFIX)g++
STRIP=$(CROSS_COMPILE_PREFIX)strip
OBJCOPY=$(CROSS_COMPILE_PREFIX)objcopy

# ---- xrscam 链接输入 ----
BIN         := xrscam
SYMBOL      := symbol.xrscam
INSTALL_DIR := ../../framework/$(PRODUCT_TYPE)/partition/app/bin

# 归档文件路径：作为 $(BIN) 的依赖，任一库更新即触发重链
LIBS-archives  = $(shell find lib_${TYPE}-static/${PRODUCT_TYPE} -name "*.a" | sort)
LIBS-archives += $(shell find ../../baseline/${BASELINE_SDK_LIB} -maxdepth 1 -name "*.a" | sort)
LIBS-archives += $(shell find ../../baseline/${BASELINE_LIB} -maxdepth 1 -name "*.a" | sort)

# 库搜索路径（-L；协议库在 a/ 子目录，海思 HiXuanyuan SDK 预编译库在 hisdk/ 子目录）
LIBPATHS  = -Llib_${TYPE}-static/${PRODUCT_TYPE}
LIBPATHS += $(shell find lib_${TYPE}-static/${PRODUCT_TYPE}/a -type d 2>/dev/null | sed 's/^/-L/')
LIBPATHS += $(shell find lib_${TYPE}-static/${PRODUCT_TYPE}/hisdk -type d 2>/dev/null | sed 's/^/-L/')
LIBPATHS += -L../../baseline/$(BASELINE_SDK_LIB)
LIBPATHS += -L../../baseline/$(BASELINE_LIB)

# -l 链接名（与归档列表同源，链接命令保持 -L/-l 形式）
LIBS-static = $(shell find lib_${TYPE}-static/${PRODUCT_TYPE} -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)
# 海思平台库
LIBS-static += $(shell find ../../baseline/${BASELINE_SDK_LIB} -maxdepth 1 -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)
# 基线库
LIBS-static += $(shell find ../../baseline/${BASELINE_LIB} -maxdepth 1 -name "*.a" | sort | sed -e s/.*lib/-l/g -e s/.a$$//)

# P3MU 不需要图像调试动态库
LIBS-dynamic :=

LDFLAGS += -Wl,--gc-sections
LDFLAGS += -Xlinker -no-enum-size-warning
LDFLAGS += -lrt -lpthread -lm -ldl
LDFLAGS += -static-libstdc++

# =============================================================================
#  目标
# =============================================================================

.PHONY: release link install clean

release:
	@set -e; for mod in $(MODS); do \
	    echo "===== [lib] $$mod ====="; \
	    $(MAKE) -C $$mod; \
	done

link: $(BIN)

install: $(BIN)
	@echo "===== [install] xrscam ====="
	@mkdir -p $(INSTALL_DIR)
	install -cv -m 777 $(BIN) $(INSTALL_DIR)/

$(BIN): $(LIBS-archives)
	$(CXX) -o $@ -Wl,-Map=edvr.map $(LIBPATHS) $(LDFLAGS) \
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

clean:
	-@for mod in $(MODS); do \
	    echo "===== [clean] $$mod ====="; \
	    $(MAKE) -C $$mod clean || true; \
	done
	@echo "===== [clean] xrscam ====="
	-rm -rf $(BIN) edvr.map $(SYMBOL)
