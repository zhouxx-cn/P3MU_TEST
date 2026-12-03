#!/usr/bin/make -f

# ThumbCamSrc 顶层构建：各模块 → 静态库 → lib_${TYPE}-static/$(PRODUCT_TYPE)/ → xrscam
# 用法：
#   make release PRODUCT_TYPE=P3MU   # 编各模块静态库并安装（build.sh a/d 步骤1）
#   make link    PRODUCT_TYPE=P3MU   # 链接 xrscam（SystemCtrl）
#   make install PRODUCT_TYPE=P3MU   # 链接并安装 xrscam 到 framework 分区
#   make clean   PRODUCT_TYPE=P3MU   # 清理各模块（不含开源库，开源库只编一次）

include profile

MODS := PUB Param RShell CircleQueue StateMachine XrsSdk UI ThumbCamDemo eventhub

# 调试用 RTSP 服务
ifeq ($(SUPPORT_RTSP_DEBUG),yes)
MODS += RtspDebug
endif

.PHONY: release link install clean

release:
	@set -e; for mod in $(MODS); do \
	    echo "===== [lib] $$mod ====="; \
	    $(MAKE) -C $$mod; \
	done

link:
	@echo "===== [link] SystemCtrl -> xrscam ====="
	$(MAKE) -C SystemCtrl link

install:
	@echo "===== [install] xrscam ====="
	$(MAKE) -C SystemCtrl install

clean:
	-@for mod in $(MODS) SystemCtrl; do \
	    echo "===== [clean] $$mod ====="; \
	    $(MAKE) -C $$mod clean || true; \
	done
