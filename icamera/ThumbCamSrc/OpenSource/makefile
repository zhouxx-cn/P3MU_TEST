#!/usr/bin/make -f
# =============================================================================
#  OpenSource/makefile  —  第三方开源库聚合构建入口
#
#  约定：每个开源库一个子目录，内含自己的 makefile，默认目标负责编译并把
#        lib<目录名>.a 安装到 ../lib_$(TYPE)-static/$(PRODUCT_TYPE)/。
#
#  “只编译一次”策略（开源代码基本不变，避免每次全量重编）：
#    - 已安装的 lib<name>.a 存在即跳过（见下方 $(INSTALL_DIR)/lib%.a 规则）；
#    - 顶层 make clean 不会清理这里，产物常驻 lib 目录；
#    - 升级某个库后，用  make <name>-clean  或  make clean  强制重编。
#
#  新增开源库：把目录名加入 OPEN_LIBS，并保证其 makefile 默认目标生成并安装
#             lib<目录名>.a 到 INSTALL_DIR 即可，无需改动本入口其它部分。
#
#  用法（由 ThumbCamSrc 顶层 makefile 驱动，也可单独使用）：
#     make        PRODUCT_TYPE=P3MU     # 编译（缺失的）全部开源库
#     make lvgl   PRODUCT_TYPE=P3MU     # 只确保某个库已安装（缺失才编）
#     make clean  PRODUCT_TYPE=P3MU     # 清理全部开源库
#     make lvgl-clean PRODUCT_TYPE=P3MU # 只清理/重置某个库
# =============================================================================

include ../profile

RM          := rm -rf
INSTALL_DIR := ../lib_$(TYPE)-static/$(PRODUCT_TYPE)

# ---- 开源库清单（每个条目 = 一个子目录 = 产出 lib<目录名>.a）----
OPEN_LIBS   := lvgl

# 已安装产物列表（存在即跳过，实现“只编一次”）
OPEN_ALIBS  := $(addprefix $(INSTALL_DIR)/lib,$(addsuffix .a,$(OPEN_LIBS)))

.PHONY: all clean $(OPEN_LIBS) $(addsuffix -clean,$(OPEN_LIBS))

all: $(OPEN_ALIBS)

# 便捷目标：make lvgl ≡ 确保 liblvgl.a 已安装（缺失才编）
$(OPEN_LIBS): %: $(INSTALL_DIR)/lib%.a

# 只编一次：已安装则跳过；缺失才进子目录编译并安装
$(INSTALL_DIR)/lib%.a:
	$(MAKE) -C $* PRODUCT_TYPE=$(PRODUCT_TYPE)

# 清理某个库：清子目录对象
$(addsuffix -clean,$(OPEN_LIBS)): %-clean:
	-$(MAKE) -C $* clean PRODUCT_TYPE=$(PRODUCT_TYPE)

clean: $(addsuffix -clean,$(OPEN_LIBS))
