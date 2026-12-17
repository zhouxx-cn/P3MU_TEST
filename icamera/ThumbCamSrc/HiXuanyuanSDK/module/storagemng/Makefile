OS_TYPE := linux
SOURCE_TREE ?= $(CURDIR)/../../../..
include $(SOURCE_TREE)/cmake/build/base.mak

MOD_CFLAGS := -DOT_MODULE=\"$(notdir $(CURDIR))\"

# include build.mak in $(SOURCE_TREE)/cmake/build
include $(BUILD_FILE)