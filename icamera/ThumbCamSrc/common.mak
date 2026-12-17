#!/usr/bin/make -f
# =============================================================================
#  common.mak — ThumbCamSrc 各模块统一构建规则（一套规则适用尽量多的模块）
#
#  约定：ThumbCamSrc 下"一个目录一个模块"，模块 makefile 只写差异部分
#  （追加 INCPATH/CFLAGS、排除文件等），最后 include ../common.mak。
#
#  默认目标 release：
#    - 递归收集本目录下（maxdepth 3）全部 *.c / *.cpp，编译到 RELEASE-$(ARCH)-static/
#      （对象目录结构与源码目录一致）
#    - 归档为 lib<目录名>.a，安装到 ../lib_${TYPE}-static/$(PRODUCT_TYPE)/
#
#  模块可用的定制点：
#    EXCLUDE_SRCS  排除的源文件（相对模块目录，如 systemd/systemd.c）
#                  注意：必须写在 include 本文件之前（下方 filter-out 为立即赋值）
#    CFLAGS/INCPATH/LFLAGS  按需追加（include 前后均可，模块自身写在 include 前）
# =============================================================================

include ../profile
include ../../../baseline/baseline_version.mk

ifneq ($(findstring $(TYPE), Hi3516CV608 Hi3516CV610),)
ARCH:=arm
CROSS_COMPILE_PREFIX=arm-v01c02s020-linux-musleabi-
CFLAGS += -mcpu=cortex-a7 -mfloat-abi=softfp -mfpu=neon-vfpv4 -fno-aggressive-loop-optimizations
CFLAGS+= -DEGUI_FOR_ICAMERA_NXP8850_BASED_DVR -DNO_USE_SQLITE3 -DDAOEX -DKDB_DEFAULT_RESOLVER=wresolver
CFLAGS += -DACTIVE_CODE_SUPPORT -DDL_ACTIVE_CODE_SUPPORT -DDEBUG_NOT_USE_OPL_LIB
CFLAGS += -Werror=return-type
LFLAGS += -fno-exceptions
endif

ifeq ($(SUPPORT_RTSP_DEBUG),yes)
CFLAGS += -D__SUPPORT_RTSP_DEBUG__
endif

CFLAGS += -D__$(TYPE)__
CFLAGS += -D__PRODUCT_$(PRODUCT_TYPE)__

CC=$(CROSS_COMPILE_PREFIX)gcc
CXX=$(CROSS_COMPILE_PREFIX)g++
AR=$(CROSS_COMPILE_PREFIX)ar
STRIP=$(CROSS_COMPILE_PREFIX)strip
RM=rm -rf
INSTALL=install -cv -m 777

# C 编译器特有的编译标志针对 C++ 无效,会有警告
CCFLAGS += -Werror=implicit-int -Werror=implicit-function-declaration -Wbad-function-cast

CFLAGS += -Werror -Wall -Werror=return-type -Wpointer-arith -Wundef -Wcast-qual\
          -ffunction-sections -fdata-sections -fno-exceptions

ifeq ($(STATIC), true)
LIBDIR=../lib_${TYPE}-static/$(PRODUCT_TYPE)
BIN=lib$(LIBNAME).a
RELEASE_DIR=RELEASE-$(ARCH)-static
else
LIBDIR=../lib_${TYPE}/$(PRODUCT_TYPE)
BIN=lib$(LIBNAME).so
RELEASE_DIR=RELEASE-$(ARCH)
CFLAGS+= -fPIC
endif

ifeq ($(DEBUG), true)
RFLAGS+= $(CFLAGS) -g -DNDEBUG
else
RFLAGS+= $(CFLAGS) -Os -DNDEBUG
endif

# 头文件依赖跟踪：编译时生成 .d，改动头文件自动触发重编
RFLAGS += -MMD -MP
DFLAGS ?=
DFLAGS += -MMD -MP

LFLAGS+= -lpthread

# ---- 头文件搜索路径 ----
# 1) 本模块全部子目录（自动，源码放哪都能互相包含）
MPATH=$(shell pwd)
OWN_DIRS=$(shell find . -maxdepth 3 -type d | grep -v '/\.' )
INCPATH += $(addprefix -I,$(OWN_DIRS))

# 2) ThumbCamSrc 跨模块公共头（PUB 为公共模块和接口所在）
INCPATH += -I../PUB -I../PUB/LogManager -I../PUB/BoradInfo  -I../PUB/mysystem
INCPATH += -I../CircleQueue -I../StateMachine -I../eventhub -I../Param -I../NET
INCPATH += -I../XrsSdk -I../XrsSdk/include

LIBNAME=$(notdir $(MPATH))

DEBUG_DIR=DEBUG-$(ARCH)
TEST_DIR=test

DEBUG_TARGET=$(DEBUG_DIR)/$(BIN)
RELEASE_TARGET=$(RELEASE_DIR)/$(BIN)
TARGETS=$(DEBUG_TARGET) $(RELEASE_TARGET)

# ---- 源码收集：递归(.c/.cpp 一视同仁)，排除 test 目录与 EXCLUDE_SRCS ----
SRC_DIRS=$(filter-out ./test $(TEST_DIR),$(OWN_DIRS))
SOURCES = $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.c) $(wildcard $(dir)/*.cpp))
SOURCES := $(subst ./,,$(SOURCES))
SOURCES := $(filter-out $(EXCLUDE_SRCS),$(SOURCES))
OBJECTS = $(SOURCES:.c=.o)
OBJECTS := $(patsubst %.cpp,%.o,$(OBJECTS))

.PHONY:release debug clean test

# 默认目标固定为 release：.d 依赖文件在下方被 include，其内的对象目标
# 会参与"首个目标"竞争，不显式指定会被抢走默认目标
.DEFAULT_GOAL := release

# 包含编译时生成的头文件依赖（gcc -MMD 生成与 .o 同名的 .d，如 system_ctrl.o -> system_ctrl.d）
-include $(addprefix $(RELEASE_DIR)/,$(OBJECTS:.o=.d))

release:$(RELEASE_TARGET)
debug:$(DEBUG_TARGET)

# 双冒号规则：模块 makefile 可再写 clean:: 追加自己的清理项，不覆盖本配方
clean::
	$(RM) $(addprefix $(RELEASE_DIR)/,$(OBJECTS) $(OBJECTS:.o=.d)) \
	      $(addprefix $(DEBUG_DIR)/,$(OBJECTS) $(OBJECTS:.o=.d)) $(TARGETS)
	$(RM) RELEASE-* DEBUG-* Release

test:release
	$(CXX) $(wildcard $(TEST_DIR)/*.c) $(wildcard $(TEST_DIR)/*.cpp) \
	       -o $(TEST_DIR)/$(LIBNAME)_test $(TESTFLAGS) $(INCPATH) $(LFLAGS) \
	       -L$(LIBDIR) -l$(LIBNAME)
	$(INSTALL) $(TEST_DIR)/$(LIBNAME)_test

# ---- 目录（order-only 依赖，不触发重编）----
$(RELEASE_DIR) $(DEBUG_DIR) $(LIBDIR):
	@mkdir -m 777 -p $@

# ---- 归档/链接 ----
$(DEBUG_TARGET):$(addprefix $(DEBUG_DIR)/,$(OBJECTS)) | $(DEBUG_DIR) $(LIBDIR)
	$(CXX) -o $@ $^ $(LFLAGS) $(DFLAGS)
	$(INSTALL) $@ $(LIBDIR)

ifeq ($(STATIC), true)
$(RELEASE_TARGET):$(addprefix $(RELEASE_DIR)/,$(OBJECTS)) | $(RELEASE_DIR) $(LIBDIR)
	@$(AR) crD $@ $^
	$(INSTALL) $@ $(LIBDIR)
else
$(RELEASE_TARGET):$(addprefix $(RELEASE_DIR)/,$(OBJECTS)) | $(RELEASE_DIR) $(LIBDIR)
	$(CXX) -shared -o $@ $^ $(LFLAGS) $(RFLAGS)
	$(STRIP) $@
	$(INSTALL) $@ $(LIBDIR)
endif

# ---- 编译规则（对象目录结构镜像源码目录）----
# 注意用 $< 只取源文件：.d 依赖生效后头文件也会成为前置，$^ 会把头文件当编译输入
$(DEBUG_DIR)/%.o:%.c
	@mkdir -p $(dir $@)
	$(CC) -c $< -o $@ $(DFLAGS) $(CCFLAGS) $(INCPATH)

$(RELEASE_DIR)/%.o:%.c
	@mkdir -p $(dir $@)
	$(CC) -c $< -o $@ $(RFLAGS) $(CCFLAGS) $(INCPATH)

$(DEBUG_DIR)/%.o:%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(DFLAGS) $(INCPATH)

$(RELEASE_DIR)/%.o:%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(RFLAGS) $(INCPATH)
