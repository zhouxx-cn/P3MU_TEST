OS_TYPE := linux
SOURCE_TREE ?= $(CURDIR)/../../../..
include $(SOURCE_TREE)/cmake/build/base.mak

SRCS_OMIT   :=
ifneq ($(CONFIG_DCF),y)
SRCS_OMIT   += $(CURDIR)/src/ss_filemng_dcf.c
else
MODULE_NAME := filemng_dcf
endif
ifneq ($(CONFIG_DTCF),y)
SRCS_OMIT   += $(CURDIR)/src/ss_filemng_dtcf.c
else
MODULE_NAME := filemng_dtcf
endif
ifneq ($(CONFIG_SUPPORT_FILE_MARKER), y)
SRCS_OMIT   += $(SRC_ROOT)/filemng_marker.c
endif

MOD_CFLAGS := -DOT_MODULE=\"$(notdir $(CURDIR))\"

# include build.mak in $(SOURCE_TREE)/cmake/build
include $(BUILD_FILE)