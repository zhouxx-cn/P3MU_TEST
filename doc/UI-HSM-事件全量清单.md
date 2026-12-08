# 附录：UI ↔ HSM 事件全量清单（补充稿）

> 配合《UI和HSM通信架构.md》使用，补充第 1、2 章未展开的两张事件表。
> 命名沿用 `eventhub` 的 `EVENTHUB_EVENT_ID(module, index) = module<<24 | index` 规则；新事件必须先在 `eventhub_app.c` 的 `g_event_table[]` 注册，否则发布/订阅返回失败。

## 0 先分清三类事件（这是补全的前提）

| 类型 | 方向 | 特征 | 例子 |
|---|---|---|---|
| **用户意图**（Intent） | UI → HSM | UI 只表达"用户想干什么"，**不含任何合法性判断** | 快门、切模式、格式化、改分辨率 |
| **结果回执**（Result） | HSM → UI | 对应某条意图的"允许/拒绝/完成/失败" | `SYS_OP_REJECTED`、`FORMAT_DONE`、`WIFI_ON_FAIL` |
| **状态广播**（State） | HSM/媒体/存储/网络 → UI | 与哪条意图无关，一直在变 | 电量、录制计时、SD 容量、横竖屏方向 |

你原来列的清单只有「意图」和少量「状态」，**缺一整类「结果回执」**——这是最容易让 UI 变成"点了没反应"的地方。

新增一个上行事件域 **`0x08 USH`（UI Session / 用户意图）**，与现有 `0x01 SYS / 0x03 MEDIA / 0x04 STORAGE / 0x05 NET / 0x07 DEVICE` 分开：上行只发意图，下行只订状态与回执，方向单一，避免同一 ID 双向复用。

---

## 1 UI 需要抛出的业务事件（UI → EventHub → HSM）

### 1.1 模式与页面（P0）

| 事件 | ID | arg1 | arg2 | 触发位置 | HSM 侧落点 |
|---|---|---|---|---|---|
| `USH_EV_MODE_SELECT` | `0x08000001` | `THUMCAM_MODE_REC/PHOTO/TIMELAPSE/PLAYBACK/SETTING` | 0 | 预览页 ▲▼ 切模式 | `IDLE_PREVIEW` 分派；录像家族内先停录再切；`USB_GROUP` 统一吞掉 |
| `USH_EV_PAGE_BACK` | `0x08000004` | 目标模式（进入前的拍摄模式） | 0 | 回放页/设置页"返回"按钮 | `PLAYBACK/SETTING_MENU` → 回 `IDLE_PREVIEW`（或原录制模式） |

> `MSG_MODE_KEY` 那条**不要复用**：它现在是"录像键循环 录像/延时/慢动作"，和"五模式选择"语义不同，硬串会错位。页面返回要显式带目标模式，别让状态机猜。

### 1.2 拍摄动作（P0）

| 事件 | ID | arg1 | arg2 | 触发位置 | HSM 侧落点 |
|---|---|---|---|---|---|
| `USH_EV_REC_START` | `0x0800000B` | 0 | 0 | 预览页 OK 键（录制模式） | `IDLE_PREVIEW` → `REC_NORMAL` |
| `USH_EV_REC_STOP` | `0x0800000C` | 0 | 0 | 录制中 OK 键 / 屏幕停止按钮 | `REC_GROUP` → 回 `IDLE_PREVIEW` |
| `USH_EV_PHOTO_SNAP` | `0x0800000D` | 0 | 0 | 预览页 OK 键（拍照模式） | `IDLE_PREVIEW` → `PHOTO_SINGLE` |
| `USH_EV_PHOTO_DELAY` | `0x0800000E` | 倒计时秒数 | 0 | 设置页定时拍照项 / 长按快门 | `IDLE_PREVIEW` → `PHOTO_DELAY` |
| `USH_EV_PHOTO_DELAY_CANCEL` | `0x0800000F` | 0 | 0 | 倒计时中再按快门 | `PHOTO_DELAY` → `IDLE_PREVIEW`（不走单拍） |
| `USH_EV_TIMELAPSE_START` | `0x08000010` | 间隔秒 | 视频时长档位 | 预览页（延时模式）OK 键 | `IDLE_PREVIEW` → `REC_TIMELAPSE` |
| `USH_EV_SLOWMOTION_START` | `0x08000011` | 倍速 2/4 | 时长档位 | 预览页（慢动作）OK 键 | `IDLE_PREVIEW` → `REC_SLOW_MOTION` |

> 延时/慢动作也可以用 `USH_EV_REC_START` 统一入口、由 `arg2` 带模式细分；两者都留是给后续"模式内再扩档位"留余地，早期建议只实现 `USH_EV_REC_START` + `arg1=子模式`，少一条是一条。

### 1.3 回放页（P1）

| 事件 | ID | arg1 | arg2 | 说明 |
|---|---|---|---|---|
| `USH_EV_PB_PREV` | `0x08000015` | 0 | 0 | 上一张/上一段，末页循环到首页 |
| `USH_EV_PB_NEXT` | `0x08000016` | 0 | 0 | 下一张/下一段 |
| `USH_EV_PB_PLAY` | `0x08000017` | 文件索引 | 0 | 播放选中的 MP4 |
| `USH_EV_PB_PAUSE` | `0x08000018` | 0 | 0 | 暂停/恢复 |
| `USH_EV_PB_DELETE` | `0x08000019` | 文件索引 | `1`=已二次确认 | **确认框由 UI 弹**，UI 确认后 arg2 置 1 再发；HSM 不重复弹 |
| `USH_EV_PB_FLUSH_LIST` | `0x0800001A` | 0 | 0 | 请求重读 SD 文件列表（删除/新增后） |

### 1.4 电源与 USB（P0/P1）

| 事件 | ID | arg1 | arg2 | 说明 |
|---|---|---|---|---|
| `USH_EV_POWER_KEY_SHORT` | `0x0800001F` | 0 | 0 | `POWER_OFF` 里 = 开机；`WORKING` 里 = 亮/熄屏切换 |
| `USH_EV_POWER_KEY_LONG` | `0x08000020` | 0 | 0 | `WORKING` 统一处理 → 关机流程 |
| `USH_EV_POWER_OFF_REQ` | `0x08000021` | 0 | 0 | 设置页"关机"项，与长按同落点 |
| `USH_EV_USB_MODE_SELECT` | `0x08000029` | `THUMCAM_USB_CHG_ONLY/UVC/MASS_STORAGE` | 0 | USB 插入弹窗选完即发（P1） |
| `USH_EV_USB_MODE_TIMEOUT` | `0x0800002A` | 0 | 0 | 弹窗 5s 无操作按默认"仅充电"，避免 U 盘模式被动进入 |

### 1.5 配置项（P1，只写配置、不跳状态）

| 事件 | ID | arg1 | 说明 | 生效时机 |
|---|---|---|---|---|
| `USH_EV_CFG_RESOLUTION` | `0x08000033` | 4K30 / 2.7K30 / 1080P60 索引 | 与 `CFG_ENCODER_FMT` 合并为 `arg1=档, arg2=H264/265` 也可 | 下一次 `REC_NORMAL` Enter |
| `USH_EV_CFG_ENCODER_FMT` | `0x08000034` | 0=H264 1=H265 | 编码格式 | 同上 |
| `USH_EV_CFG_LOOP_REC` | `0x08000035` | 0/1 | 循环录像 | 同上 |
| `USH_EV_CFG_PREREC` | `0x08000036` | 0/1 | 预录制（**仅普通录像支持**） | 同上 |
| `USH_EV_CFG_OSD` | `0x08000037` | 0/1 | 水印开关 | 同上 |
| `USH_EV_CFG_LANGUAGE` | `0x08000038` | `ui_lang_id_t` | 语言（即时生效） | 立即，UI 自己刷 + 存配置 |
| `USH_EV_CFG_BRIGHTNESS` | `0x08000039` | 0~100 | 背光亮度 | 立即（需驱动 PWM） |
| `USH_EV_CFG_SAVER_TIMEOUT` | `0x0800003A` | 0/30/60/180s | 屏保超时 | 立即（重设 HSM 定时器） |
| `USH_EV_CFG_AUTO_POWEROFF` | `0x0800003B` | 0/60/180/300/600s | 自动关机 | 立即 |
| `USH_EV_CFG_AUTO_ROTATE` | `0x0800003C` | 0/1 | 自动横竖屏 | 立即 |
| `USH_EV_CFG_LED` | `0x0800003D` | 0/1 | 指示灯 | 立即 |
| `USH_EV_CFG_SOUND` | `0x0800003E` | bit0 开机音 / bit1 按键音 | 提示音 | 立即 |
| `USH_EV_CFG_TIME_DATE` | `0x0800003F` | 0 | 请求进入时间设置（带负载：年月日时分 + 格式） | 立即对时 |
| `USH_EV_CFG_PHOTO_PIXEL` | `0x08000049` | 64M/48M/36M 索引 | 拍照像素 | 下一次 `PHOTO_*` Enter |
| `USH_EV_CFG_TIMELAPSE_INTERVAL` | `0x0800004A` | 1/2/5/10/30/60s | 缩时间隔 | 下一次 `REC_TIMELAPSE` Enter |
| `USH_EV_CFG_SLOWMOTION` | `0x0800004B` | 2/4 倍 | 慢放倍数 | 下一次 `REC_SLOW_MOTION` Enter |

> 这 15 条本质是"写一个全局配置结构体"。**如果嫌状态机被写配置事件污染**，可以把它们收在一个 `MSG_CFG_UPDATE(param=配置项ID, value)` 里（一条消息 + 一个配置项表），`thumcam_hsm.c` 只增加一个 `handle_cfg_update()`，比塞十几个 case 干净得多，推荐这个做法。

### 1.6 系统操作（P0，必须带回执）

| 事件 | ID | arg1 | 说明 |
|---|---|---|---|
| `USH_EV_SD_FORMAT` | `0x08000041` | 0 | 只在 `SETTING_MENU`/`IDLE_PREVIEW` 受理；`REC_*`、`PLAYBACK`、`USB_MASS_STORAGE` 一律拒绝（U 盘模式卡被主机挂载，必失败） |
| `USH_EV_FACTORY_RESET` | `0x08000042` | `0`=保留 SD 卡，`1`=含卡 | 只允许在设置页/预览受理，先停业务再执行 |
| `USH_EV_SD_SAFE_EJECT` | `0x08000043` | 0 | 设置页"安全卸载 SD"，用于拔卡前封包，防 MP4 损坏 |
| `USH_EV_FW_UPGRADE_SD` | `0x08000044` | 0 | SD 卡升级（检测升级包后确认执行） |
| `USH_EV_FW_UPGRADE_APP` | `0x08000045` | 0 | APP 推送升级的"用户已同意"回执 |
| `USH_EV_USER_ACTIVITY` | `0x08000047` | 0 | 触摸滑动、菜单滚动等**不产生业务动作**的交互，仅用于重置屏保/休眠/自动关机计时（对应 `ThumCam_HSM_NotifyActivity()`） |
| `USH_EV_INFO_QUERY` | `0x08000046` | 查询项（型号/版本/容量） | 只读查询，可用只读接口，不必过 HSM |

### 1.7 不必上行（UI 自己处理，别加事件）

焦点移动、页面栈 push/pop、toast 与确认框显示、下载 APP 二维码、设备信息展示、焦点组恢复、多语言文案渲染。**这些一旦做成事件，EventHub 会被刷屏，异步队列深度只有 32，容易把关键事件挤掉。**

---

## 2 UI 需要关注的事件（HSM/业务层 → EventHub → UI）

### 2.1 系统与状态（P0）

| 事件 | ID | arg1 / 负载 | UI 用途 |
|---|---|---|---|
| `SYS_EV_STATE_CHANGED` | `0x01000001` | arg1=from 名, arg2=to 名（或状态枚举），payload=状态名串 | 页面主切换、状态栏图标总开关。**一次派发最多一条**，连续跳转（`POWER_OFF→WORKING→IDLE_PREVIEW`）只报一条 |
| `SYS_EV_OP_REJECTED` | `0x01000008` | arg1=原因码（`NEED_STOP_REC` / `USB_MODE_NO_REC` / `SD_NOT_READY` / `BUSY` / `LOW_BAT`） | 弹 toast「当前模式不支持」；**没有这条，用户按了没反应会以为死机** |
| `SYS_EV_CFG_CHANGED` | `0x01000009` | arg1=配置项 ID, arg2=新值 | 设置页显示项回填、多语言重绘触发 |
| `SYS_EV_SAVER_ON` / `SAVER_OFF` | `0x01000002` / `0x01000003` | 0 | 背光关/开。**建议背光归状态机统一发事件**，UI 别自己按计时器关，否则屏保中仍在画动画 |
| `SYS_EV_SLEEP_ENTER` / `SLEEP_WAKE` | `0x01000004` / `0x01000005` | 0 | 休眠前保存 UI 上下文、唤醒后恢复 |
| `SYS_EV_AUTO_POWEROFF_COUNTDOWN` | `0x01000006` | arg1=剩余秒 | 倒计时弹窗，"轻触屏幕取消" |
| `SYS_EV_POWER_OFF_DONE` | `0x01000007` | 0 | 播放关机动画、熄灭屏幕后正式下电 |
| `SYS_EV_BOOT_READY` | `0x01000010` | 0 | 开机动画结束、首屏可显示（HSM 已进 `IDLE_PREVIEW`） |

### 2.2 存储（P0）

| 事件 | ID | 负载 | UI 用途 |
|---|---|---|---|
| `STORAGE_EV_SD_INSERT` | `0x04000001` | 总容量/剩余容量/簇大小 | 状态栏容量显示、隐藏"无卡"提示、刷新回放列表 |
| `STORAGE_EV_SD_REMOVE` | `0x04000002` | 0 | 清空回放列表缓存、显示"无 SD 卡"、**不要立刻删文件缩略图** |
| `STORAGE_EV_SPACE_UPDATE` | `0x04000003` | 剩余字节 | 状态栏剩余时长/张数 |
| `STORAGE_EV_FULL` | `0x04000004` | 0 | 录像停止提示 + 引导去格式化 |
| `STORAGE_EV_IO_ERROR` | `0x04000005` | 错误码 | 「卡异常，请格式化」弹窗 |
| `STORAGE_EV_FORMAT_STARTED` | `0x04000006` | 0 | 全屏遮罩"正在格式化，请勿断电" |
| `STORAGE_EV_FORMAT_PROGRESS` | `0x04000007` | 0~100 | 进度条（透明遮罩，禁按键） |
| `STORAGE_EV_FORMAT_DONE` | `0x04000008` | 总容量 | 关遮罩 + toast「格式化完成」+ 刷新容量 |
| `STORAGE_EV_FORMAT_FAIL` | `0x04000009` | 错误码 | toast「格式化失败(0x..)」，可重试 |

### 2.3 网络（P1）

| 事件 | ID | 负载 | UI 用途 |
|---|---|---|---|
| `NET_EV_WIFI_ON_DONE` | `0x05000001` | SSID / IP | 状态栏 WiFi 图标亮、设置页显示热点名 |
| `NET_EV_WIFI_ON_FAIL` | `0x05000002` | 错误码 | 图标打叉 + toast；**必须有失败路径，否则 loading 永久转圈** |
| `NET_EV_WIFI_OFF_DONE` | `0x05000003` | 0 | 图标灭 |
| `NET_EV_APP_CONNECTED` / `DISCONNECTED` | `0x05000004` / `0x05000005` | 设备数 | 状态栏连机提示；断开时自动退 APP 相关浮层 |
| `NET_EV_TRANSFER_PROGRESS` | `0x05000006` | 已传/总数/文件名 | 下载进度（注意频率，UI 侧做 100ms 节流） |

### 2.4 媒体与业务进度（P0）

| 事件 | ID | 负载 | UI 用途 |
|---|---|---|---|
| `MEDIA_EV_REC_START` | `0x03000001` | 分辨率/帧率/预录状态 | 红点开始闪、计时清零 |
| `MEDIA_EV_REC_STOP` | `0x03000002` | 时长/文件路径/大小 | 红点灭、显示本次时长 |
| `MEDIA_EV_REC_TICK` | `0x03000004` | 已录秒数 | 1Hz 计时。**建议由媒体层发**，UI 不要自己数（分片会中断自计时） |
| `MEDIA_EV_SEGMENT_DONE` | `0x03000003` | 新段文件名 | 循环录像刷剩余容量 |
| `MEDIA_EV_PHOTO_DONE` | `0x03000005` | 路径/尺寸/大小 | 定格动画、闪白、缩略图角标 |
| `MEDIA_EV_PHOTO_COUNTDOWN` | `0x03000006` | 剩余秒 | 大字号倒计时 |
| `MEDIA_EV_PB_LIST_READY` | `0x03000007` | 文件数/总大小 | 回放页填充缩略图列表 |
| `MEDIA_EV_PB_FILE_INFO` | `0x03000008` | 时长/分辨率/时间戳 | 回放页信息栏 |
| `MEDIA_EV_ERROR` | `0x0300000A` | 错误码 | 「录制失败」提示（编码器/VENC 异常） |

### 2.5 设备与姿态（P0/P1）

| 事件 | ID | 负载 | UI 用途 |
|---|---|---|---|
| `DEVICE_EV_BATTERY_LEVEL` | `0x07000001` | 百分比 + 电压 + 充电态 | 状态栏电量（建议 ≤1Hz） |
| `DEVICE_EV_CHARGING_START/STOP` | `0x07000002` / `0x07000003` | 0 | 电池图标加闪电 |
| `DEVICE_EV_BAT_LOW` | `0x07000004` | 剩余百分比 | 低电弹窗 + 强制退设置页 |
| `DEVICE_EV_OVER_TEMP` | `0x07000005` | 温度 | 过热告警，遮挡拍摄按钮 |
| `DEVICE_EV_USB_INSERTED` | `0x07000006` | 0 | **触发「请选择 USB 模式」弹窗**（UI 主动弹，不靠 HSM 驱动页面） |
| `DEVICE_EV_USB_REMOVED` | `0x07000007` | 0 | 关弹窗、回预览 |
| `DEVICE_EV_USB_MODE_ACTIVE` | `0x07000008` | 模式枚举 | 显示「UVC 模式中 / U 盘模式中」角标，禁用快门 |
| `DEVICE_EV_ORIENTATION_CHANGED` | `0x07000009` | 0=竖 1=横 | **自动横竖屏的 UI 侧重排**。这条最容易被漏，漏了就只能整页重建，会闪 |

### 2.6 升级（P2）

| 事件 | ID | 负载 | UI 用途 |
|---|---|---|---|
| `SYS_EV_UPGRADE_PROGRESS` | `0x0100000D` | 0~100 | 升级进度条（禁按键、禁休眠） |
| `SYS_EV_UPGRADE_DONE` / `FAIL` | `0x0100000E` / `0x0100000F` | 错误码 | 提示后重启 / 提示失败原因 |

### 2.7 你原清单缺的 5 个（按重要性排序）

1. **`SYS_EV_OP_REJECTED`** —— 所有"意图被拒"的统一出口，不补则大量静默失败。
2. **`MEDIA_EV_REC_START/STOP/TICK`** —— 录制红点、计时不能靠 UI 自己推。
3. **`DEVICE_EV_ORIENTATION_CHANGED`** —— 自动横竖屏需求是硬指标，UI 必须收到姿态。
4. **`STORAGE_EV_FORMAT_*` 四段回执** —— 格式化是最长的一次阻塞感操作。
5. **`DEVICE_EV_USB_INSERTED`** —— USB 模式的入口弹窗由 UI 弹，但触发信号得从 HSM 来。

---

## 3 落地约定（写进代码前先定死）

1. **方向单一**：`0x08 USH` 只由 UI 发布、HSM 订阅；下行只用 `SYS/MEDIA/STORAGE/NET/DEVICE`。同一 ID 不允许双向。
2. **UI 订阅一律 `EVENTHUB_DELIVER_ASYNC`**，回调里**只做 `ui_msgq_post()`**，一秒都不许碰 LVGL。回调拿到的 `event` 指针仅回调期间有效，要带数据就拷贝进自己消息体的定长字段。
3. **负载 ≤512 字节**，内部 `eventhub_publish` 已做深拷贝；大文件/大表传索引，别塞进 payload。
4. **异步队列只有 32 深**，队满即返回 `QUEUE_FULL` 并告警。所以：电量、传输进度、录制 tick 这类高频事件必须**在源头节流**（电量 1Hz、进度 100ms、tick 1Hz），否则会把 `SD_REMOVE`、`OP_REJECTED` 这类关键事件挤掉——**关键事件宁可改成 SYNC 投递**。
5. **用户意图类必须登记为"用户活动"**，UI 的每一次真实交互都要 `ThumCam_HSM_NotifyActivity()`（或发 `USH_EV_USER_ACTIVITY`），否则"用户点着屏幕设备却熄屏"。
6. **屏保叠加的查询语义**：UI 判断"是否在录像"用 `ThumCam_HSM_IsInState(&rec_group_state)`，判断"当前屏幕显示什么"用 `GetStateName()`。`SCREEN_SAVER` 期间 `GetStateName()` 返回屏保名，但录像仍在跑——用状态名判录制会让红点在屏保时灭掉。
7. **UI 初值补查**：UI 晚于 HSM 启动时，订阅之前发生的事件用 `eventhub_get_event_history()` 补一次，避免电量/SD/语言初值错误。
8. **`MSG_MODE_KEY` 不复用**，`USH_EV_MODE_SELECT` 独立新增。

> （注：部分内容由豆包 AI 生成）