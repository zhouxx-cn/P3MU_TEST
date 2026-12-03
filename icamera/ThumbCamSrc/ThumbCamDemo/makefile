# ThumbCamDemo 模块：UI 接入 demo，聚合为 libThumbCamDemo.a
include ../common.mak

# UI 各子模块头 + LVGL
INCPATH += -I../UI/ui_main -I../UI/ui_video -I../UI/ui_input -I../UI/ui_common \
           -I../UI/ui_font -I../UI/ui_menu -I../OpenSource/lvgl
# openh264 头（baseline 3rd 已在 common.mak）
CFLAGS += -DLV_CONF_INCLUDE_SIMPLE -Wno-error
