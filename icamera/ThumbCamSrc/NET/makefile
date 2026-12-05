# =============================================================================
#  NET —— 拇指相机网络模块 makefile
#
#  裁剪宏：
#    SUPPORT_AIC_BLUETOOTH=yes  → -D__SUPPORT_AIC_BLUETOOTH__（AIC8800D80 蓝牙）
#    SUPPORT_ETH_WIRED=yes     → -D__SUPPORT_ETH_WIRED__（有线仅产测）
#  未开启时对应源文件被 EXCLUDE_SRCS 裁剪，不参与编译链接。
# =============================================================================

# 先加载 profile：下方裁剪宏判断依赖其中的 SUPPORT_AIC_BLUETOOTH / SUPPORT_ETH_WIRED
include ../profile

# ---- AIC 蓝牙 SDK 头文件（atbm_nimble_api / XRSBLE_L1 / XRSBLE_L2）----
CFLAGS += -I./ble

# 蓝牙（AIC8800D80 Combo）：关则裁剪 net_bt.c
ifneq ($(SUPPORT_AIC_BLUETOOTH),yes)
EXCLUDE_SRCS += net_bt.c
else
CFLAGS += -D__SUPPORT_AIC_BLUETOOTH__
endif

# 有线仅产测版本编译；量产默认裁剪
ifneq ($(SUPPORT_ETH_WIRED),yes)
EXCLUDE_SRCS += net_eth.c
else
CFLAGS += -D__SUPPORT_ETH_WIRED__
endif

include ../common.mak
