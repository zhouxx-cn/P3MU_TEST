# UI 模块：拇指相机自研 UI，聚合为单一 libUI.a（LVGL 由 ../OpenSource 单独编 liblvgl.a）
#  源码按 8 个子目录隔离(ui_common/ui_font/ui_main/ui_video/ui_input/ui_statusbar/
#  ui_menu/ui_setting/ui_popup)，common.mak 自动递归收集；
#  排除参考示例 ui_integration_example.c
EXCLUDE_SRCS := ui_main/ui_integration_example.c
# param_apply.h：EVENTHUB_CFG_* 参数域 ID 权威定义
INCPATH += -I../SystemCtrl
include ../common.mak

INCPATH+= -I../OpenSource/lvgl

# LVGL 用 "lv_conf.h"（位于 ui_common/，经 common.mak 的 -I../UI/ui_common 命中）
CFLAGS += -std=gnu11 -fno-strict-aliasing -Wno-unused-parameter -DLV_CONF_INCLUDE_SIMPLE
# lvgl 头文件存在未定义宏的条件编译（LV_USE_CALENDAR_HEADER_* 等），关闭 -Wundef
# UI 代码惯用 (int)(intptr_t)ptr 与 (lv_style_t *)const 返回值，关闭对应严格检查
# （CCFLAGS 在命令行位于 CFLAGS 之后，需单独放宽）
CFLAGS += -Wno-undef -Wno-bad-function-cast -Wno-cast-qual
CCFLAGS += -Wno-bad-function-cast
