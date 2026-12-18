# NET —— 拇指相机网络模块（重构设计与开发说明）

拇指相机（P3MU）网络模块。从 IPC 项目老 `INet` 重构而来：只保留 **WiFi（STA/AP）+ 蓝牙（AIC8800D80 Combo 共存）+ 有线（仅产测）**，
彻底剥离 4G、FTP、邮件/短信报警、金睿/北纬云卡、P2P/NVR 等全部 IPC 业务。

本 README 是网络模块框架设计与开发的唯一文档。

---

## 1. 重构目标与裁剪清单

| 项 | 老 IPC INet | 拇指相机 NET |
|---|---|---|
| WiFi | 有，混杂在 INet.cpp | 独立 `net_wifi.c`，只做 STA/AP |
| 有线 | 常驻业务 | 仅产测版本编译（`SUPPORT_ETH_WIRED=yes`），量产固件整文件裁剪 |
| 蓝牙 | 混在 INet.cpp（`btProTestFuncThread` 等） | 独立 `net_bt.c`，AIC8800D80 Combo 真实对接，与 WiFi 文件级解耦 |
| 4G | `__MODULE_4G_SUPPORT__` 一堆接口 | **全部删除，不保留宏** |
| FTP / 邮件 / 短信报警 | 有 | **全部删除** |
| 金睿 / 北纬云卡 / P2P / NVR / DID 申请 | 有 | **全部删除** |
| 线程 | 13+ 条 | 2 条（WiFi 连接监控 + 路由检查） |
| 事件输出 | 回调函数直连业务 | 只投递 eventhub，不直接调用业务 |
| 配置存储 | 模块内自行存取 | 只读写 param，不管理存储 |
| WiFi 模式记忆 | 存 conn_cfg 落盘 | **不记忆**：启动一律默认关 WiFi（见 6.1） |

---

## 2. 目录结构与文件拆分

```
NET/
├── makefile             模块构建：裁剪宏（SUPPORT_ETH_WIRED / SUPPORT_AIC_BLUETOOTH）、EXCLUDE_SRCS、-I./ble
├── net_api.h            对外唯一公共接口（net_* 门面 + 全部公共类型；业务只 include 这一个头）
├── net_api.c            网络总管：初始化编排、WiFi/有线 网络仲裁、路由检查线程（照 IPC OperateRouterThreadProcess）、net_* 门面转发、shell/event 封装、net_debug_dump
├── net_internal.h       模块内部共享（WiFi 内部实现声明 + shell/event 封装；业务侧禁止 include）
├── net_wifi.c           WiFi 实现：STA 连接（wpa_cli 编程 + DHCP）/扫描、AP 启停、模式切换、用户 AP 开关、休眠/唤醒、产测 STA、连接监控线程
├── net_bt.c             蓝牙实现：AIC8800D80 Combo 真实对接（atbm_nimble_api + XRSBLE_L2）
├── net_eth.c            有线实现：仅 SUPPORT_ETH_WIRED=yes 时编译进固件
├── ble/                 AIC 蓝牙 SDK 头文件（atbm_nimble_api.h / XRSBLE_L1.h / XRSBLE_L2.h / XRSBLE_TypeDefComm.h）
└── README.md            本文档
```

> **对外边界**：业务（UI / SystemCtrl / 产测 / RShell）**只 include `net_api.h`**，只见 `net_*` 门面函数与公共类型，
> 不感知 `net_wifi_* / net_bt_* / net_eth_*` 子命名与 `net_internal.h`。

**老文件处置（已彻底从磁盘删除，不再参与编译）**：

| 老文件 | 处置 |
|---|---|
| `INet.cpp`（13942 行）/ `INet.h` | **删除**，按第 9 节迁移表拆分可用逻辑 |
| `wifi.c`（3639 行） | **删除**，扫描/连接/状态查询精简并入 `net_wifi.c`；删除 conn_cfg 落盘（改走 param） |
| `wireless.h` / `iwlib.h` | **删除**，wapi 解析改走 `wpa_cli`，不再依赖 iwlib |
| `ping.c` / `ping.h` | **删除**，连接检测改走 `wpa_cli` / `ifconfig`，不再依赖 ping |

> 上述文件已从工程移除，`NET/makefile` 亦不再需要对应 `EXCLUDE_SRCS`。

**依赖方向（禁止反向）**：

```
业务(UI / SystemCtrl / 产测 / RShell) ──► net_api.h（net_* 门面，对外唯一头）
                                   │
              ┌────────────────────┼────────────────────┐
              ▼                    ▼                    ▼
          net_wifi.c           net_bt.c            net_eth.c(产测)
              │                    │                    │
              └────────► net_api.c（门面转发 + 网络仲裁 + eventhub 投递）┘
                                   │
                                   ▼
              eventhub ─► StateMachine/hsm_event ─► HSM 状态机
```

- `net_wifi.c` **不得** include `net_bt.c`/蓝牙头，蓝牙业务互不感知（Combo 共存由驱动/固件层保证）；
- 任何子模块不得直接调用 UI / 状态机 / 业务回调，只能 `eventhub_publish*`（经 `net_publish*` 封装）；
- NET **不感知 HSM**：网络事件只投 eventhub；

---

## 3. 对外接口（net_api.h）—— net_* 门面与类型仲裁

`net_api.c` 是**网络总管**：统一管理 WiFi / 蓝牙 / 有线三个通道，向上提供 `net_*` 门面接口，
业务只认 `net_api.h`，不直接触碰 `net_wifi_* / net_bt_* / net_eth_*` 子实现。WiFi 走门面转发，
蓝牙/有线由 `net_bt.c / net_eth.c` 直接实现 `net_bt_* / net_eth_*`（声明同在 `net_api.h`）。

```c
typedef enum {
    NET_TYPE_NONE = 0,   /* 无网络 */
    NET_TYPE_WIFI,       /* 当前走 WiFi */
    NET_TYPE_ETH,        /* 当前走有线（仅产测版本可能出现） */
} net_type_e;

int         net_init(void);      /* 初始化：默认关 WiFi；产测模式读 SdTypeNetCfg.ini 走 STA；起监控线程 */
void        net_uninit(void);    /* 反初始化：停监控线程、关 WiFi/有线、注销资源 */
net_type_e  net_get_cur_type(void);          /* 当前通道：有线优先，其次 WiFi，否则 NONE */
int         net_get_ip_addr(char *ip_buf, int out_size);

/* —— 休眠/唤醒 生命周期（状态机对接用）—— */
int net_on_sleep(void);   /* 进入休眠：关 WiFi + 关蓝牙 */
int net_on_wake(void);    /* 退出休眠：按用户 AP 开关恢复 WiFi(AP)；蓝牙由状态机按工作态 net_bt_start/stop */
```

**状态映射约定（拇指相机 vs 常联网 IPC）**：

| 相机状态 | WiFi | 蓝牙 |
|---|---|---|
| 工作态 | 平时关；仅用户手动 / APP 经蓝牙触发时起 AP | 开（`net_bt_start`） |
| 休眠态 | 关（`net_on_sleep`） | 关（`net_on_sleep`） |
| 产测态 | STA：读 `SdTypeNetCfg.ini` 连指定路由 | 按产测需要（`NET_BT_MODE_PROTEST`） |

> 拇指相机大部分时间**不需要开 WiFi**（区别于 IPC 常联网）；WiFi 仅在连 APP、产测、OTA 等场景开启。

### 3.1 WiFi 门面（net_api.h，转发到 net_wifi_* 内部实现）

```c
typedef enum {
    NET_WIFI_MODE_NONE = 0,   /* WiFi 关闭 */
    NET_WIFI_MODE_STA,        /* STA：连路由器 */
    NET_WIFI_MODE_AP,         /* AP：相机热点 */
} net_wifi_mode_e;

/* 基础接口（net_* 门面） */
net_wifi_mode_e net_get_wifi_mode(void);
int  net_sta_connect(const char *ssid, const char *passwd);  /* 连接结果走事件 */
int  net_sta_disconnect(void);
int  net_scan(net_wifi_ap_t *aps, int max_cnt);              /* 同步扫描，结果返回调用者 */
int  net_get_wifi_status(net_wifi_status_t *st);     /* 已连接时含 ssid/rssi/ip */

/* —— 用户 AP 开关 / 产测（对外，状态机/APP 调用）—— */
int  net_set_ap_switch(int on);   /* 用户 AP 开关（手动/APP 触发），持久化到 param ap_switch */
int  net_get_ap_switch(void);     /* 读用户 AP 开关（默认 0） */
```

> 休眠/唤醒动作原语 `net_wifi_sleep/net_wifi_wake` 为内部实现，对外统一走 `net_on_sleep/net_on_wake`（见 3 节生命周期）。

- STA 配置（SSID/密码）**写入 param**（`param_set_value_*` 只写内存树，随后显式调 `param_save()` 原子落盘，见 `wifi_param_set_str`），网络模块不自建配置文件；
- AP 配置**不进 param**：SSID/密码为固件宏，见 6.5。

### 3.2 蓝牙接口（net_api.h 声明，net_bt.c 实现）—— AIC8800D80 Combo 真实对接

模组为 **AIC8800D80**（WiFi + BLE Combo）。蓝牙逻辑对齐 IPC 项目
（`aiot_hi3516cv610/iCamera/`）`__SUPPORT_AIC_BLUETOOTH__` 实现，**两套栈勿混用**：

- **AIC 路径（本模块用）**：驱动 `atbm_nimble_api.h`（`BluetoothOpen/BluetoothSendData/BluetoothClose`）
  + 协议 `XRSBLE_L1/L2`（App 配网），依赖设备侧守护进程 `lbh_server`，链接 `liblbh_client.a` + `libXRSBleCommuProtocol.a`；
- **H383U 路径（勿用）**：`his_ble_api.h`（`His_BLE_*`）+ `libhisble.a`，仅 H383U 模组使用。

```c
typedef enum {
    NET_BT_MODE_GENERAL = 0,  /* 通用：App 配网（XRSBLE_L2） */
    NET_BT_MODE_PROTEST,      /* 产测：蓝牙产测（scan/connect 对端） */
} net_bt_mode_e;

typedef enum {
    NET_BT_STATUS_OFF = 0,    /* 关闭 */
    NET_BT_STATUS_ON,         /* 已开启（广播中） */
    NET_BT_STATUS_CONNECTED,  /* 已连接对端 */
} net_bt_status_e;

int net_bt_start(net_bt_mode_e mode);   /* 开蓝牙（与 WiFi 可同时开启，互不冲突） */
int net_bt_stop(void);                  /* 关蓝牙 + 停 XRSBLE_L2 + 停 lbh_server */
int net_bt_is_open(void);
int net_bt_get_status(net_bt_status_t *st);
```

蓝牙对外同样只投递事件（`EVENTHUB_EV_BT_STATE_CHANGED`），不回调业务；App 配网数据经
`XRSBLE_L2` 解析（WiFi SSID/密码 base64、时区）后触发 `net_wifi_sta_connect` 并抛事件。
**net_wifi.c 不 include 任何蓝牙头**，仅共存。部署与约束见第 11 节。

### 3.3 有线接口（net_api.h 声明，net_eth.c 实现，仅产测）

```c
int net_eth_up(void);                      /* 拉起 eth0、DHCP */
int net_eth_get_status(net_eth_status_t *st);  /* 链路/IP/速率，供产测判定 PASS */
```

仅在 `SUPPORT_ETH_WIRED=yes` 时编译；量产固件调用点用同一宏包住。

### 3.4 调试接口（netinfo）

```c
void net_debug_dump(void);   /* 打印网络调试信息（net type/ip/wifi mode/conn/ssid/rssi/ap_switch/bt/eth） */
```

- 对接 **RShell**：命令 `netinfo`（`RShell/RShellCmd.c` 注册 `{"netinfo", shell_cmd_netinfo}`）→ 调 `net_debug_dump()`；
- 输出走日志（`OPEN_LOG_W`），经 `netinfo` 软链（`/tmp/usr/bin/netinfo`）或 UDP 8822 触发；
- 内部按裁剪宏输出：蓝牙段 `__SUPPORT_AIC_BLUETOOTH__`、有线段 `__SUPPORT_ETH_WIRED__`。

---

## 4. 线程模型（精简）

老 INet 常驻 13+ 线程（PushInit、Check、IPAdjust×2、OperateRouter、SendWifiTestCommand、
ApStaStatusCheck、btProTest、FtpOperate、ApplyDID、DomainResolution、UdpPush、SwitchSTAConnect…）。
拇指相机**只保留 2 条常驻线程**：

| 线程 | 文件 | 职责 | 命名（PRT_TID_NAME） |
|---|---|---|---|
| WiFi 连接监控线程 | `net_wifi.c` | 周期（默认 2s）读 wpa_supplicant 状态：连接/断开/信号变化 → 状态去重后投递 eventhub；连接建立后发起 udhcpc 获取 IP（空 IP 重试）；检测到断开按策略自动重连 | `net_wifi_mon` |
| 路由检查线程 | `net_api.c` | 周期（默认 1s）仲裁网络通道（eth>wifi>none），类型变化/置脏时按 IPC `OperateRouterThreadProcess` 同款动作更新整个系统路由（见 4.1） | `net_route_chk` |

设计要点：

- 监控周期用 `sleep` 低频轮询，**不做**高频探测；不阻塞 HFSM 线程；
- 状态变化**去重**后才发事件（避免抖动刷事件总线）；
- 扫描（`net_scan`）是同步短操作，由调用方（UI/产测）在自己的上下文发起，**不开专线程**；
- 事件分发复用 eventhub 自带异步派发线程，NET 不再自建派发线程；
- 所有 `pthread_create` 必须 `PRT_TID_NAME("net_xxx")`，共享状态加互斥锁。

### 4.1 路由管理线程（照 IPC OperateRouterThreadProcess）

网络状态变化后由路由检查线程**统一更新整个系统路由**（只做路由，不做 DNS/hosts），
路由手术动作与 IPC 老项目 `OperateRouterThreadProcess`（`iCamera/DVR_SDK/NET/INet.cpp`）完全一致：

1. `operate_router delRoute eth0` + `operate_router delRoute wlan0`（先清两网卡路由）；
2. `route -n`（调试打印路由表）；
3. 按当前活跃通道 `operate_router addRoute wlan0` / `addRoute eth0`（有线优先；全断只清不加）；
4. `echo <1|3|0> > /tmp/.effect_net_card`（1=有线 3=无线 0=无，标记当前有效网卡，IPC 下游读此文件）；
5. 清 ARP 缓存：`arp -n|awk '/^[1-9]/{print "arp -d  " $1}'`（IPC 同款命令，防切换后不能上外网）；
6. `route -n`。

触发与防抖（同 IPC）：

| 条件 | 行为 |
|---|---|
| 网络类型变化（有线↔无线↔无） | 更新路由；**有线断开回落**（ETH→WIFI/NONE）累计 5 次检测（约 5s）才切换，防网线抖动（同 IPC `lan_break_count>=5`） |
| IP/网卡更新（`net_notify_link_changed` 置脏） | 通道不变也立即重刷路由（同 IPC `bNeedUpdateRouter`） |
| 无变化 | 1s 周期轮询兜底，不做手术 |

职责拆分（消除旧 `net_update_cur_type` 的锁重入隐患）：

- `net_arbitrate`：纯计算仲裁结果（eth>wifi>none），不碰 `g_type_lock`；
- `net_type_commit`：diff 后发布 `EVENTHUB_EV_NET_TYPE_CHANGED`（类型不变不发事件）；
- `net_apply_route`：照 IPC 执行路由手术。

`net_notify_link_changed` 只做**置脏**（轻量、可任意上下文调用），由路由检查线程 1s 内收敛。

---

## 5. 配置持久化（param）

网络模块**只读写 param，不管理配置存储**。

| section | key | 类型 | 说明 |
|---|---|---|---|
| `wifi` | `ssid` | str | STA 目标 SSID |
| `wifi` | `passwd` | str | STA 密码 |
| `wifi` | `dhcp` | int | 1 DHCP / 0 静态（静态 IP 参数按需再加） |
| `wifi` | `ap_switch` | int | 用户 AP 开关：1 开（唤醒/触发时起 AP）/ 0 关，默认 0 |
| `bt` | `name` | str | 蓝牙广播名（可选，缺省用固件前缀 `P3MU-CAM`） |

- **不保存 WiFi 模式（`wifi.mode` 已移除）**：启动一律默认关 WiFi，运行模式由产测/用户开关/APP 触发决定，不持久化；
- 读写统一走 `param_get_value_*` / `param_set_value_*`；注意 `param_set_value_*` **只改内存树不落盘**，持久化必须显式调 `param_save()`（`param_api.c` 中两者分离，勿臆测 set 即落盘）；
- AP 的 SSID/密码**不写 param、UI 不提供修改**（见 6.5）；
- 参数文件损坏时回退 `param_resume_default()`。

---

## 6. 重要业务约束（强制）

### 6.1 启动默认关 WiFi，不记忆 WiFi 模式

设备启动 `net_init()` 一律把 WiFi 置 `NET_WIFI_MODE_NONE`，**不读、不写、不恢复**任何 `wifi.mode`。
WiFi 仅在以下场景开启：产测（STA）、用户手动开 AP、APP 经蓝牙交互自动开 AP、OTA 等。
（对应 `net_wifi_init`：`g_mode = NET_WIFI_MODE_NONE`，无 param 恢复分支。）

### 6.2 STA 与 AP 互斥

同一时刻只能跑一个模式。

```
set_mode(TARGET):
    cur = get_mode()
    if cur == TARGET: return 0            /* 自切换空操作 */
    if cur != NONE:  stop(cur)            /* 先 stop：关 wpa/hostapd、释放 wlan0 */
    if TARGET != NONE: start(TARGET)      /* 再 start：拉起目标模式 */
    状态变化投递 EVENTHUB_EV_WIFI_MODE_CHANGED   /* 不再写 param mode */
```

- `stop` 未确认完成（子进程退出、接口 down）不得 `start`；
- 任一步失败：保持 `NONE` 状态、投递错误事件、返回 -1，**不允许出现半开状态**。

### 6.3 STA 连接流程（wpa_cli 运行时编程 + DHCP，对齐 IPC wifi_set_conn_cfg）

`sta_start()` 不是"只起 wpa_supplicant"，而是复刻 IPC `wifi_set_conn_cfg`（`iCamera/modules/wifi/wifi.c`）
的 wpa_cli 运行时编程流程，连接建立后再跑 DHCP：

```
sta_start():
    killall wpa_supplicant / udhcpc；ifconfig wlan0 up
    生成最小 wpa 配置（仅 ctrl_interface + update_config=1，网络参数不写静态文件）
    wpa_supplicant -B -iwlan0 -Dnl80211 -c /tmp/wpa_supplicant.conf -f /tmp/wpa.log
    等 wpa_cli status 就绪（最多 1s，控制通道未起则报错返回）
    sta_apply_conn_cfg(ssid, passwd):
        list_networks 行数-2 → 逐个 disable_network + remove_network   /* 清旧网络 */
        add_network（轮询 5×10ms 等条目生成；清空后 id 固定为 0）
        空密码 → set_network 0 key_mgmt "NONE"                          /* 开放网络 */
        有密码 → psk 长度 8~63 校验 → set_network 0 psk \"<转义>\"，
                 IsStringInCommand 校验 OK，失败回退 iwpriv wlan0 set WPAPSK="<转义>"
        set_network 0 scan_ssid 1 / priority 1                          /* 隐藏 SSID 也扫 */
        set_network 0 ssid \"<转义>\"，失败回退 iwpriv wlan0 set SSID="<转义>"
        save_config → enable_network 0
监控线程（wpa_state=COMPLETED 即连接建立）:
    killall udhcpc + udhcpc -i wlan0 -t 3 -T 3 -A 3 -f -q -n &          /* 对齐 auto_wifi.sh */
```

- **转义** `sta_escape_str`：逐字符前加 `\`（同 IPC `convertSpecialCharInString`），配合命令里
  `\"…\"` 引号保证特殊字符密码/SSID 原样传给 wpa_cli；
- **psk/ssid 下发** 用 `IsStringInCommand(cmd, "OK")` 校验，失败回退 `iwpriv`（同 IPC）；
- **DHCP 必须在连接建立后发起**：过早发起会因重试耗尽拿不到租约（对齐 P3MU `auto_wifi.sh`）；
- 监控线程兜底：已连接但连续 5 次（约 10s）无 IP 则重发 DHCP（防 udhcpc 早退）。

### 6.4 产测模式走 STA（读 SdTypeNetCfg.ini，对齐 P3MU）

产测模式（`IsProductMode()` 为真）下调 `net_wifi_protest_connect()`：

1. 读 `PRODUCTTEST_WIFI_FILE` = `/tmp/app/disk/mmcblk0p1/SdTypeNetCfg.ini`（`checkSDCard` 生成）；
2. 用 **Param 模块 ini 解析器** `cfg_*`（`cfg_new_instance` + `cfg_load_file_ro` + `cfg_get_value_str`）读 `[INet_Cfg]` 段的 `Wlan_SSID` / `Wlan_Key`（禁止自写 fopen 解析）；
3. 拿到 SSID 后调 `net_wifi_sta_connect(ssid, passwd)` 连接指定路由；无文件/无 SSID 返回 -1。

格式示例：

```ini
[INet_Cfg]
Wlan_SSID=TestRouter
Wlan_Key=12345678
```

> **WPA（wpa_supplicant）只在产测模式（STA）开启**；AP 模式走 hostapd，不启 wpa_supplicant。

### 6.5 AP 配置写死固件 + AP 触发时机

```c
/* net_api.h —— 产线/研发固化，UI 与 param 均不可改 */
#define NET_WIFI_AP_SSID    "ThumbCam-XXXX"   /* 量产前统一替换，XXXX=SN 后缀可由产测写入 */
#define NET_WIFI_AP_PASSWD  "12345678"
```

**AP 触发时机（用于连 APP）**：

- 用户手动开启（UI 调 `net_set_ap_switch(1)`）；
- APP 探测到蓝牙交互后自动开启（蓝牙配网流程触发 `net_set_ap_switch(1)`）；
- 退出休眠后按用户开关恢复（`net_on_wake`）。

### 6.6 休眠 / 唤醒（状态机对接）

| 动作 | WiFi | 蓝牙 |
|---|---|---|
| 进入休眠 `net_on_sleep()` | `net_wifi_sleep()`：关 WiFi（模式 NONE） | `net_bt_stop()` |
| 退出休眠 `net_on_wake()` | `net_wifi_wake()`：按 `ap_switch` 起 AP / 保持关 | 由状态机按工作态 `net_bt_start/stop` |

> `net_on_sleep/net_on_wake` 已实现动作原语；与 HSM 状态机的具体对接由后续状态机侧接入（见 7 节）。

### 6.7 WiFi + 蓝牙 Combo 共存（AIC8800D80）

- 模组 **AIC8800D80** 内 WiFi + BLE 同芯，两者**可同时开启**，互不冲突；
- `net_wifi.c` 与 `net_bt.c` 文件级隔离，互不 include，NET 层不做互斥编排；
- 共存冲突（2.4G 共存、共天线）由模组固件/驱动保证；
- 蓝牙开关失败不得影响 WiFi 状态机，反之亦然（各自独立报错事件）；
- 蓝牙裁剪宏：`SUPPORT_AIC_BLUETOOTH=yes` → `-D__SUPPORT_AIC_BLUETOOTH__`
  （对齐 IPC 的宏命名，参考 `aiot_hi3516cv610/iCamera/DVR_SDK/common.mak`）。

---

## 7. 事件输出（eventhub）与 HSM 桥接

NET 只抛事件，**不直接调用任何业务**；业务（HSM 状态机、UI）自行订阅并裁决。

现有事件（`eventhub_events.h`）：

| 事件 | 触发时机 |
|---|---|
| `EVENTHUB_EV_WIFI_CONNECTED` | STA 获得 IP，负载 = ssid 字符串 |
| `EVENTHUB_EV_WIFI_DISCONNECTED` | STA 断开 |
| `EVENTHUB_EV_WIFI_MODE_CHANGED` | WiFi 模式变化，arg1 = net_wifi_mode_e |
| `EVENTHUB_EV_NET_TYPE_CHANGED` | 网络通道变化，arg1 = net_type_e |
| `EVENTHUB_EV_ETH_LINK_CHANGED` | 有线链路变化（仅产测），arg1 = 0/1 |
| `EVENTHUB_EV_BT_STATE_CHANGED` | 蓝牙状态变化，arg1 = net_bt_status_e |
| `EVENTHUB_EV_BT_RECV_DATA` | 蓝牙收到原始数据 |
| `EVENTHUB_EV_APP_CONNECTED` / `DISCONNECTED` / `APP_COMMAND` | APP 连接/指令（APP 协议栈投递） |

- 归属 StateMachine；`ThumCam_HSM_Start()` **内部**创建订阅者并入队，`ThumCam_HSM_Stop()` **内部**注销，业务(Net/XrsCam)无需显式调用；
- 订阅 `EVENTHUB_EV_WIFI_* / NET_TYPE_CHANGED / ETH_LINK_CHANGED`；
- 收到后 `ThumCam_HSM_PostEvent(MSG_WIFI_CONNECTED / MSG_WIFI_DISCONNECTED / MSG_WIFI_MODE_CHANGED / MSG_NET_TYPE_CHANGED / MSG_ETH_LINK_CHANGED, ...)`；
- `ThumCam_HSM_PostEvent` 是开放接口，桥接随状态机自管理，无需经 SystemCtrl/NET 中转；
- 网络模块**不感知** HSM 存在，只认 eventhub —— 后续增删订阅者无需改 NET 代码。

---

## 8. 初始化与生命周期接入（main / 状态机）

`SystemCtrl/xrscam.c`：

```c
#include "net_api.h"           /* 对外唯一网络头 */

int main(void)
{
    ...
    param_init();               /* 1. 配置先就绪：net 要读 wifi 配置 */
    eventhub_app_init();        /* 2. 事件总线就绪：net 要投事件 */
    ...
    net_init();                 /* 3. 网络初始化（默认关 WiFi；产测则读 ini 走 STA；起监控线程） */
    ...
    ThumCam_HSM_Start();        /* 4. 状态机启动 */
    ...
}
```

状态机/休眠调度对接（接口已就绪）：

```c
net_on_sleep();   /* 进入休眠：关 WiFi + 蓝牙 */
net_on_wake();    /* 退出休眠：按用户 AP 开关恢复 WiFi(AP)；蓝牙按工作态 net_bt_start/stop */
```

退出路径：`net_uninit()` 放在进程收尾（当前 main 为常驻循环，可不调，但接口需具备可重入的安全反初始化）。

---

## 9. 老代码迁移映射表

| 老 INet 能力 | 迁移去向 |
|---|---|
| `NET_GetStatus` / 连接状态 | `net_get_wifi_status()` |
| `NET_SetIPAddress*` / DHCP 系列 | `net_eth.c`（产测）；STA 侧走 `wifi.dhcp` 配置 |
| WiFi 扫描/连接（wifi.c 大部分） | `net_wifi.c`（连接流程对齐 `wifi_set_conn_cfg`：wpa_cli 运行时编程 + iwpriv 回退 + DHCP，见 6.3） |
| `ApStaStatusCheckThread` | `net_wifi.c` 监控线程（合并为单线程） |
| `SendWifiTestCommandThread` / `btProTestFuncThread` | 删除；产测逻辑改由产测模块调用 `net_eth_*` / `net_wifi_*` 同步接口 |
| 4G 全部 `Net_*4G*` | **删除** |
| `NET_SetFtpParam` / FtpOperateThread | **删除** |
| Email / 短信报警、IPAction/PHYAction 联动 | **删除** |
| 金睿 / 北纬云卡、DID 申请（ApplyDID）、P2P/Tutk/Ulk | **删除** |
| DNS 解析线程、UDP Push | **删除**（无云业务） |
| `OperateRouterThreadProcess` 路由操作线程 | `net_api.c` 路由检查线程（`net_route_chk`）：保留路由手术动作，去掉 DNS/hosts 部分（见 4.1） |
| `NET_ReActive` / `NET_CheckStatus` | 简化为 `net_wifi.c` 监控线程内的重连逻辑 |
| `ping.c` 连通性检测 | **删除**，改走 `wpa_cli` / `ifconfig` |
| `iwlib.h` / `wireless.h` wapi 解析 | **删除**，改走 `wpa_cli` |
| AIC8800D80 蓝牙（`__SUPPORT_AIC_BLUETOOTH__`） | `net_bt.c`：`atbm_nimble_api`（Bluetooth\*）+ `XRSBLE_L2` + `lbh_server`（见第 11 节） |

---

## 10. 编译与裁剪

### 10.1 模块接入构建

1. `ThumbCamSrc/makefile`：`MODS` 增加 `NET`；
2. `NET/makefile`：

```make
# ---- AIC 蓝牙 SDK 头文件（atbm_nimble_api / XRSBLE_L1 / XRSBLE_L2）----
CFLAGS += -I./ble

# 蓝牙（AIC8800D80 Combo）：关则裁剪 net_bt.c
ifneq ($(SUPPORT_AIC_BLUETOOTH),yes)
EXCLUDE_SRCS += net_bt.c
else
CFLAGS += -D__SUPPORT_AIC_BLUETOOTH__
endif

# 是否支持有线
ifneq ($(SUPPORT_ETH_WIRED),yes)
EXCLUDE_SRCS += net_eth.c
else
CFLAGS += -D__SUPPORT_ETH_WIRED__
endif

include ../common.mak
```

> `INet.cpp / INet.h / wifi.c / ping.c / ping.h / iwlib.h / wireless.h` 已从磁盘删除，无需 `EXCLUDE_SRCS` 排除。

3. `profile`：

```
SUPPORT_AIC_BLUETOOTH=yes#     #AIC8800D80 蓝牙（对齐 IPC 宏名）
SUPPORT_ETH_WIRED=no#          #支持有线网口
```

复用 `SUPPORT_RTSP_DEBUG` 的既有宏裁剪模式；`common.mak` 的 `-D__$(TYPE)__ -D__PRODUCT_$(PRODUCT_TYPE)__`
可用于产测版区分（如 `-D__PRODUCT_TEST__`）。

### 10.2 产测版本矩阵

| 版本 | `SUPPORT_AIC_BLUETOOTH` | `SUPPORT_ETH_WIRED` | 编入文件 |
|---|---|---|---|
| 量产固件 | yes | no | net_api.c / net_wifi* / net_bt |
| 产测固件 | yes | yes | 上述 + net_eth.c |

---

## 11. AIC 蓝牙部署与依赖（lbh_server）

**运行期依赖（设备侧）**：

| 项 | 路径 / 说明 |
|---|---|
| 守护进程 | `/usr/sbin/lbh_server`（`net_bt_start` 自动拉起：`lbh_server -p /usr/sbin/ble_userconfig.json -s ble usb &`） |
| 配置 | `/usr/sbin/ble_userconfig.json` |
| 停止 | `net_bt_stop`：`killall -9 lbh_server` |

**编译期依赖（链接）**：

| 库 | 来源 | 提供符号 |
|---|---|---|
| `liblbh_client.a` | `icamera/TestDir/lib/lib_Hi3516CV608/P3MU/` → 复制到 `ThumbCamSrc/lib_Hi3516CV608-static/P3MU/` | `BluetoothOpen/BluetoothSendData/BluetoothClose` |
| `libXRSBleCommuProtocol.a` | 同上 | `XRSBLE_L1_RecvProcess` / `XRSBLE_L2_Init` / `XRSBLE_L2_UnInit` 等 |

> 顶层链接（`ThumbCamSrc/makefile`）用 `find lib_...-static/P3MU -name "*.a"` 自动纳入，
> `--start-group/--end-group` 保证交叉引用顺序安全，无需手动排序。

**关键约束**：

- **XRSBLE_L2 收包回调内禁止调用 XRSBLE 协议库接口（会死锁）**；需回包时走信号量 + 独立发送线程异步（当前最小实现不主动回包）；
- App 配网字段（SSID/密码）为 **base64**，`net_bt.c` 解码后再连 STA；
- `atbm_nimble_api.h` 等 4 个头文件已拷入 `NET/ble/`，随工程编译；
- 勿用 `His_BLE_*` / `libhisble.a`（H383U 模组路径）。

---

## 12. 资源开销预算

| 项 | 预算 |
|---|---|
| 常驻线程 | 2（`net_wifi_mon` 32KB + `net_route_chk` 16KB） |
| 静态内存 | 事件缓冲复用 eventhub（≤512B/事件）；扫描结果数组由调用方提供 |
| 动态内存 | 原则上不 malloc；确需则判空、成对释放 |
| 二进制体积 | 迁移后 libNET.a 相对老 INet 预期 >70% 削减（剥离 4G/FTP/P2P） |

---

## 13. 已知限制 / 待办

- [ ] HSM 状态机侧接入 `net_on_sleep` / `net_on_wake`（接口已就绪，状态机后续对接）；
- [ ] 工作态开蓝牙 / 休眠态关蓝牙的调度由状态机调用 `net_bt_start/stop`（接口已就绪）；
- [ ] 蓝牙 `GET_INFO` 回包（协议版本 / 5G 查询）需在回调外线程发送，避免 XRSBLE 死锁，业务按需补；
- [ ] 蓝牙广播名 / MAC 产品化（当前固定 `P3MU-CAM` + 名称派生 MAC，可改 param/产测写入）；
- [ ] `net_get_cur_type` 有线优先仲裁在有线+WiFi 同时可用时的切换策略确认；
- [ ] AP SSID 后缀与 SN 绑定策略（产测写入方式）待产测方案确定；
- [ ] STA 静态 IP 参数是否需要（当前仅 DHCP 开关）。

---

## 14. 测试要点

1. **启动默认关 WiFi**：重启后 WiFi 模式恒为 NONE，不残留 wpa/hostapd 进程；
2. **模式互斥**：STA→AP→STA 连续切换 100 次，无半开状态、无 wpa/hostapd 残留进程；
3. **产测 STA**：放置 `SdTypeNetCfg.ini` 后进产测，自动读账号密码连指定路由并取到 IP；
4. **AP 固化**：AP SSID/密码不可被 UI/param 修改，重启后仍为固件值；
5. **休眠/唤醒**：`net_on_sleep` 后 WiFi/蓝牙均关；`net_on_wake` 后按 `ap_switch` 恢复 AP；
6. **AP 触发**：手动开 AP / APP 经蓝牙交互自动开 AP 两条路径都生效；
7. **监控线程**：路由器断电，2s 内出 `WIFI_DISCONNECTED`；恢复后自动重连且事件不抖动；
8. **Combo 共存**：WiFi 传输中开关蓝牙 50 次，WiFi 不掉线；蓝牙配对中 WiFi 正常连接；
9. **蓝牙配网**：App 下发 SSID/密码（base64）后自动连 STA 并抛 `BT_STATE_CHANGED(CONNECTED)`；
10. **事件解耦**：无任何订阅者时 NET 全部接口正常工作（不依赖业务在线）；
11. **产测裁剪**：量产固件 map 文件确认无 `net_eth` 符号；产测固件 `net_eth_up` 可拉起并取到 IP；
12. **反初始化**：`net_uninit` 后线程退出、可再次 `net_init`（无泄漏、无野指针）；
13. **调试命令**：RShell 执行 `netinfo` 输出当前 net type/ip/wifi mode/ssid/rssi/ap_switch/bt 状态；
14. **路由更新**：STA 连上/断开后 `route -n` 确认默认路由切到 wlan0/被清；`/tmp/.effect_net_card` 内容与当前通道一致（1/3/0）；
15. **路由回落防抖**：有线断开后约 5s 才回落无线路由（同 IPC），网线快速插拔不抖动；
16. **路由手术与 IPC 一致**：对比 IPC 设备同场景 `route -n` 输出（delRoute 两卡 → addRoute 活跃卡 → 清 ARP）；
17. **STA 连接完整性**：`wpa_cli list_networks` 只剩 1 条目标网络且 `wpa_state=COMPLETED`，随后取到 IP（DHCP）；覆盖 WPA-PSK（含特殊字符密码）、开放网络、隐藏 SSID 三类路由；
18. **STA 连接失败处理**：错密码连续失败由监控线程自动重连；wpa_cli 通道未就绪时报错返回、不残留半配置状态。
