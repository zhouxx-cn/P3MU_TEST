#!/bin/sh

# ============================================
# 自动连接WiFi脚本 (嵌入式Linux环境)
# ============================================

# WiFi配置参数（请根据实际情况修改）
WIFI_SSID="TP-LINK_ZXX"
WIFI_PSK="zhouxx123"
WIFI_INTERFACE="wlan0"
WPA_CONF="/mnt/mtd/etc/wifi.conf"
WPA_LOG="/tmp/wpa.log"

# 超时配置（单位：秒）
SCAN_TIMEOUT=10
CONNECT_TIMEOUT=30
DHCP_TIMEOUT=15

# --------------------------------------------
# 工具函数：检查命令是否存在
# --------------------------------------------
check_tool() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "错误: 未找到工具 $1，请确认系统已安装"
        exit 1
    fi
}

# --------------------------------------------
# 步骤0: 环境检查
# --------------------------------------------
echo "=== 开始自动连接WiFi ==="

check_tool /usr/sbin/wpa_supplicant
check_tool /usr/sbin/wpa_cli
check_tool udhcpc
check_tool ifconfig

# 检查无线网卡是否存在
if ! ifconfig "$WIFI_INTERFACE" >/dev/null 2>&1; then
    echo "错误: 网卡 $WIFI_INTERFACE 不存在"
    exit 1
fi

# 确保网卡处于UP状态
ifconfig "$WIFI_INTERFACE" up

# --------------------------------------------
# 步骤1: 启动 wpa_supplicant
# --------------------------------------------
echo "启动 wpa_supplicant..."

# 先清理可能残留的旧进程，避免冲突
killall wpa_supplicant >/dev/null 2>&1
sleep 1

/usr/sbin/wpa_supplicant -B -Dnl80211 -i"$WIFI_INTERFACE" -c "$WPA_CONF" -f "$WPA_LOG"
if [ $? -ne 0 ]; then
    echo "错误: wpa_supplicant 启动失败，请检查日志: $WPA_LOG"
    exit 1
fi

# 等待wpa_supplicant就绪
echo "等待 wpa_supplicant 就绪..."
for i in $(seq 1 "$SCAN_TIMEOUT"); do
    if /usr/sbin/wpa_cli -i "$WIFI_INTERFACE" status >/dev/null 2>&1; then
        echo "wpa_supplicant 已就绪"
        break
    fi
    sleep 1
done

# 再次确认
if ! /usr/sbin/wpa_cli -i "$WIFI_INTERFACE" status >/dev/null 2>&1; then
    echo "错误: wpa_supplicant 无法响应"
    exit 1
fi

# --------------------------------------------
# 步骤2: 配置并连接WiFi
# --------------------------------------------
echo "正在配置网络: $WIFI_SSID"

# 移除旧配置（可选，确保从干净状态开始）
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" remove_network all >/dev/null 2>&1

# 添加新网络
NETWORK_ID=$(/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" add_network)
if [ -z "$NETWORK_ID" ] || [ "$NETWORK_ID" = "FAIL" ]; then
    echo "错误: 添加网络失败"
    exit 1
fi

echo "网络ID: $NETWORK_ID"

# 设置SSID和密码
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" set_network "$NETWORK_ID" ssid "\"$WIFI_SSID\""
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" set_network "$NETWORK_ID" psk "\"$WIFI_PSK\""

# 启用网络
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" enable_network "$NETWORK_ID"
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" select_network "$NETWORK_ID"

# --------------------------------------------
# 步骤3: 等待连接成功
# --------------------------------------------
echo "等待连接建立..."
for i in $(seq 1 "$CONNECT_TIMEOUT"); do
    STATUS=$(/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" status 2>/dev/null | grep wpa_state)
    echo "  当前状态: $STATUS"

    if echo "$STATUS" | grep -q "COMPLETED"; then
        echo "WiFi连接成功!"
        break
    fi
    sleep 1
done

if ! /usr/sbin/wpa_cli -i "$WIFI_INTERFACE" status 2>/dev/null | grep -q "COMPLETED"; then
    echo "错误: WiFi连接超时，请检查SSID/密码是否正确，或信号是否良好"
    exit 1
fi

# --------------------------------------------
# 步骤4: 获取IP地址 (udhcpc)
# --------------------------------------------
echo "正在请求IP地址..."

# 先释放旧IP，避免冲突
killall udhcpc >/dev/null 2>&1
sleep 1

udhcpc -i "$WIFI_INTERFACE" -t 3 -T 3 -A 3 -f -q -n &
UDHCPC_PID=$!

# 等待DHCP完成
for i in $(seq 1 "$DHCP_TIMEOUT"); do
    IP_ADDR=$(ifconfig "$WIFI_INTERFACE" 2>/dev/null | grep "inet addr" | awk -F: '{print $2}' | awk '{print $1}')
    if [ -n "$IP_ADDR" ]; then
        echo "IP地址获取成功: $IP_ADDR"
        break
    fi
    sleep 1
done

#开启telnetd
telnetd -p 24

# 最终状态展示
echo ""
echo "=== WiFi连接状态 ==="
/usr/sbin/wpa_cli -i "$WIFI_INTERFACE" status 2>/dev/null | grep -E "ssid|bssid|ip_address|wpa_state"
echo "===================="