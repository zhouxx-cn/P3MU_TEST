OS_TYPE := linux
SOURCE_TREE ?= $(CURDIR)/../../../..
include $(SOURCE_TREE)/cmake/build/base.mak

INC_CFLAGS += -I$(MWARE_ROOT)/ndk/code/mediaserver/adapt/aenc/include
MOD_CFLAGS := -DOT_MODULE=\"$(notdir $(CURDIR))\"

# include build.mak in $(SOURCE_TREE)/cmake/build
include $(BUILD_FILE)