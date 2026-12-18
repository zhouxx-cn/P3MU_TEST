# hsm — 拇指相机整机层次化状态机（HFSM）模块

拇指相机整机业务的层次化状态机（Hierarchical Finite State Machine）核心模块。
纯 C、零第三方依赖（仅 pthread），基于开源 HSM 引擎（MIT）封装，
配套消息队列、单线程派发器和系统定时器，可对接 LVGL GUI、按键检测、
APP 远程协议等任意事件生产者。

本 README 是状态机设计与使用的唯一文档（引擎跳转回调调用序的专项详解另见
[doc/HSM状态跳转机制.md](../../doc/HSM状态跳转机制.md)）。

---

## 1. 目录结构

```
statemachine/
├── hsm.h / hsm.c               开源 HSM 引擎（MIT，https://github.com/Ye-Zenghui/hsm 拷贝适配）
├── thumcam_hsm.h               对外唯一公共接口（消息枚举 / 状态声明 / API）
├── hsm_internal.h              框架内部结构（业务层勿 include）
├── thumcam_hsm.c               框架封装：消息队列 + 单线程派发 + 系统定时器 + 反向事件发布
├── hsm_event.c / hsm_event.h   eventhub → HSM 全量事件桥（状态机唯一事件入口）
├── hsm_states_sys.c        系统与生命周期状态（关机/产测/工作父态/休眠）
├── hsm_states_record.c     录像家族状态（普通/延时/慢动作）
├── hsm_states_photo.c      拍照家族状态（单拍/倒计时）
├── hsm_states_page.c       页面类业务状态（回放/设置）
├── hsm_states_usb.c        USB 插入家族状态（仅充电/UVC/存储）
├── makefile                    复用 common.mak，产出 libstatemachine.a
└── README.md                   本文档
```

---

## 2. 架构分层

```
事件源（多线程）                            UI / 业务回执
┌─────────────────────────────────────────────────┐
│  input_key_ctrl(SystemCtrl)      UI 页面(意图)  │
│  硬件检测(SD/USB/电池/温度)   媒体完成(MEDIA)   │
└──────────────────┬──────────────────────────────┘
                   │ eventhub 发布（0x02 KEY / 0x08 USH / 0x04 / 0x07 / 0x03）
                   ▼
┌─────────────────────────────────────────────────┐
│  hsm_event.c：eventhub → HSM 唯一桥              │
│  订阅 USH 意图 + 原始按键 + 硬件/媒体事件，      │
│  翻译为 MSG_* 经 ThumCam_HSM_PostEvent() 入队    │
├─────────────────────────────────────────────────┤
│  statemachine                                    │
│  消息队列(64) → HFSM派发线程 → hsm引擎状态跳转  │
│  屏保/休眠/自动关机定时器（每轮循环轮询）         │
└──────────────────┬──────────────────────────────┘
                   │ 状态机反向发布 eventhub(0x01 SYS 域)
                   │ STATE_CHANGED / MODE_CHANGED / CFG_CHANGED / OP_REJECTED
                   ▼
┌─────────────────────────────────────────────────┐
│  UI 订阅回执 → 页面栈导航 + 状态栏/页面刷新      │
└─────────────────────────────────────────────────┘
```

**分层原则（重要）**：

1. 所有输入统一经 **eventhub 汇聚**：按键源（`SystemCtrl/input_key_ctrl.c`）发布
   0x02 KEY 域、UI 消费按键后发布 0x08 USH 意图域、硬件检测发布 0x04/0x07 域；
2. `hsm_event.c`（本模块内）是 eventhub → HSM 的**唯一桥**：把意图/硬件事件翻译为
   `MSG_*` 入队，状态机单点裁决；
3. 状态机反向**只发布事件**：状态切换发布 `EVENTHUB_EV_SYS_STATE_CHANGED`、
   模式变化发布 `SYS_MODE_CHANGED`、配置变化发布 `SYS_CFG_CHANGED`、
   拒绝意图发布 `SYS_OP_REJECTED`；UI 订阅回执驱动页面导航与刷新
   （`ThumCam_HSM_RegisterStateChangeCb()` 回调保留，当前由事件流替代）；
4. 状态机**不直接调用** UI 和媒体驱动。ISP/VENC/AAC/SD/LVGL 等硬件与媒体动作
   在 Enter/Exit 回调里只写 `TODO(业务层)` 占位注释（统一 `HWSLOT` 宏输出日志），
   由上层业务实现。

---

## 3. 状态层级

```
top_state（引擎内置根，兜底吞掉一切未处理事件）
├── POWER_OFF                关机（插USB仅充电，不自动开机）
├── PRODUCT_TEST             产测模式（上电检测SD产测标记；当前仅状态壳）
└── WORKING【超级父：SD拔出/低电/过热/长按关机/自动关机 统一处理】
    ├── SYS_SLEEP            休眠：关 ISP/VENC/音频，任意键唤醒回待机（真状态；息屏是信号，见下）
    ├── REC_GROUP            录像父：开机默认域（停组待机）；OK 停录回组待机（组即模式页）
    │   ├── REC_NORMAL       普通录像（停录收尾由 EXIT 统一执行）
    │   ├── REC_TIMELAPSE    延时缩时录像（延时摄影模式 REC_START 进入）
    │   └── REC_SLOW_MOTION  慢动作录像（慢动作模式 REC_START 进入）
    ├── PHOTO_GROUP          拍照父：拍完 MSG_PHOTO_DONE 统一回组待机（组即拍照模式页）
    │   ├── PHOTO_SINGLE     单拍
    │   └── PHOTO_DELAY      倒计时拍照（倒计时中取消意图 = 取消）
    ├── PLAYBACK             回放（循环翻页 / 删除 / PAGE_BACK 返回）
    ├── SETTING_MENU         设置菜单（只改内存配置，不碰硬件）
    └── USB_GROUP            USB 插入：弹 UI 选模式；家族内禁录像/拍照
        ├── USB_CHG_ONLY     仅充电（默认）
        ├── USB_UVC          UVC（MSG_USB_MODE_SELECT 选择）
        └── USB_MASS_STORAGE U 盘
```

**关键机制**：

| 机制 | 实现方式 |
|---|---|
| 事件上浮 | 子状态 `return HSM_UNHANDLED()` → 自动交给父状态 → 直到根 |
| 工作中屏蔽休眠 | 结构组按 current 位置（is_page）判断：录像中/拍照中 UNHANDLED（WORKING 丢弃），停组待机/拍照模式页/设置页直接进 SYS_SLEEP |
| 组态模式页 | 停录由组统一裁决回父组（叶子 REC_STOP 上浮）、拍完由叶子回父组（PHOTO_DONE）：引擎保证目标为**激活祖先**时不重 ENTRY（hsm.c），组 ENTRY/EXIT 只在跨域进出时触发，域资源不抖动；录/停由 current 位置区分，组本身即模式页 |
| 录像允许息屏 | `MSG_SAVER_TIMEOUT` 上浮 WORKING 统一 `hsm_set_screen_off(true)`：纯标志 + 背光单点，零 EXIT/ENTRY，录像不中断 |
| 唤醒只亮屏 | screen_off 时活动事件（`is_screen_wake_event`：模式/起停录/拍照/翻页/返回等）由派发线程翻标志并**丢弃**，不重放业务 |
| 背光单点管理 | `hsm_update_backlight()`：灭 = `screen_off` 或 current∈{SYS_SLEEP, POWER_OFF}，任何互迁不闪屏 |
| 屏保下的业务事件 | 业务链不退出，分片完成/停录等事件照常处理（息屏 tick 推送只看状态不看背光） |
| USB 插入 | 任意状态插 USB → 停止当前业务（录像则停录）→ 切 USB_GROUP（WORKING 兜底） |
| USB 禁录像 | USB_GROUP 父状态吞掉 REC/PHOTO/模式切换类意图并发布 OP_REJECTED 回执 |
| 兄弟状态互斥 | HSM 单 current 天然互斥（USB 三模式、录像三模式） |

**屏保（息屏）是"信号"而不是状态**：

息屏只翻转 `screen_off` 标志（`g_hfsm.screen_off`），背光由 `hsm_update_backlight()`
单点控制，状态机**不跳转**——业务链零 EXIT/ENTRY，录像继续：

```c
hsm_set_screen_off(true);   /* SAVER_TIMEOUT 上浮 WORKING 统一置信号（只翻标志+背光） */
hsm_set_screen_off(false);  /* 活动事件唤醒：派发线程拦截事件、只亮屏丢弃事件 */
```

`SYS_SLEEP` 仍是真状态（非工作状态超时进入：停组待机/拍照模式页/设置页）；
息屏/亮屏
没有任何 EXIT/ENTRY 回调，也没有事件重放问题（唤醒事件本来就不补发）。
UI 判断"屏幕是否点亮"用 `ThumCam_HSM_IsScreenOff()`，判断业务态用
`GetStateName` / `IsInState`。

> 勿把息屏建成状态、勿往引擎加 `HSM_TRAN_KEEP` / `HSM_RESUME` 之类的魔改
> （历史实现已剥离，引擎与上游开源原版对齐：https://github.com/Ye-Zenghui/hsm）。

> 跳转时 EXIT/ENTRY/INIT 的完整调用序、状态树图解与新增状态 Checklist，
> 详见 [doc/HSM状态跳转机制.md](../../doc/HSM状态跳转机制.md)。

---

## 4. 各状态设计说明（Enter / Exit / 事件处理与设计理由）

### POWER_OFF 关机（初始态）

- Enter：全部媒体硬件关闭（ISP/VENC/AUDIO）；屏幕熄灭；低功耗待命，
  维持电池检测、按键检测。
- Exit：电源按键短按（`MSG_KEY_POWER_SHORT`，input_key_ctrl → eventhub KEY 域 →
  hsm_event.c 翻译）开机 → `WORKING`（其 INIT 落 `REC_GROUP` 停组待机）。
- 事件处理：电源键短按=开机；USB 插入=仅充电，**不自动开机**；
  定时器超时（屏保/休眠/自动关机）、用户活动、长按电源、低电/过热告警在待命
  基态静默吞掉（无业务意义，避免 default 告警噪音）。

> 样机（IPC 三键板）无电源键，xrscam.c 启动后投一次 `MSG_KEY_POWER_SHORT`
> 模拟上电开机；真机删除该行由电源键事件驱动。

> 理由：拇指相机装电池/插 USB 即上电，"上电 ≠ 开机"，POWER_OFF 是通电待命
> 基态；关机插 USB 只充电，不启动业务。

### PRODUCT_TEST 产测模式

- 触发：上电阶段检测 SD 卡产测标记文件，直接切入，跳过正常业务。
- Enter：关闭 ISP 预览；加载产测私有 WiFi，启动产测指令服务
  【当前仅搭建状态壳，具体产测业务后续实现】。
- Exit：产测标记消失 / 收到产测退出指令，切回 `POWER_OFF`。

> 理由：独立分支，工厂产测逻辑不污染正常业务状态。

### WORKING【超级父状态，所有正常业务的父】

- Enter：初始化电池管理、自动关机/休眠/屏保计时器；亮屏并开启 UI 子码流推流
  （已接通 `sysctrl_ui_start_pushstream`）；打开 ISP/VPSS 通路、3A/EIS/重力传感器
  【TODO(业务层)，原 IDLE_PREVIEW 通路职责上移至此，EXIT 不关】。
- Exit：跳转关机，停止全部定时器。
- 子状态不处理的上浮事件在此统一处理：
  1. `MSG_SD_REMOVE`：正在录像则停录，弹窗，切回预览；
  2. `MSG_BAT_LOW`：低电告警；阈值过低触发关机；
  3. `MSG_OVER_TEMP`：停止编码、弹窗，严重直接关机；
  4. `MSG_KEY_POWER_LONG`：长按电源执行关机流程（含屏保/休眠/录像/USB 各态）；
  5. `MSG_KEY_POWER_SHORT`：toggle 息屏（`hsm_set_screen_off` 翻转 screen_off）；
     休眠中的唤醒由 `SYS_SLEEP` 自行处理（TRAN 回 REC_GROUP）；
  6. `MSG_CFG_UPDATE`：配置更新统一入口（写内存配置 + 超时类立即生效 +
     发布 CFG_CHANGED 回执）；
  7. `MSG_AUTO_POWEROFF`：自动关机；
  8. `MSG_SLEEP_TIMEOUT`：兜底丢弃——能上浮到这里说明子状态是工作状态
     （录像中/拍照中、USB 中、回放中）；非工作状态（停组待机/拍照模式页/
     设置页）自行 `HSM_TRAN(&sys_sleep_state)`；
  9. `MSG_USB_INSERT`：**任意子状态插 USB → 停止当前业务（录像则停录）→
     切 USB_GROUP**。"先停业务再切换"的顺序由状态链退出语义天然保证
     （跳转时源业务链的 EXIT 会执行，业务层在 EXIT 里停录/停拍）；
  10. `MSG_USER_ACTIVITY`：静默处理——活动计时已在派发线程重置
      （`is_user_activity()`），事件本身无业务动作，不透传 default 告警。

> 核心价值：SD 异常、低电、过热、关机逻辑只写一份，所有子状态共享。

### 屏保息屏（screen_off 信号，不是状态）

- 息屏：`MSG_SAVER_TIMEOUT` 上浮 WORKING → `hsm_set_screen_off(true)`——
  只翻标志 + 背光单点判灭；ISP/VENC/AAC **保持不变**，零 EXIT/ENTRY。
- 亮屏：活动事件（`is_screen_wake_event`）由派发线程拦截——
  `hsm_set_screen_off(false)` 并**丢弃该事件**（不重放业务语义）；
  `MSG_KEY_POWER_SHORT` 不拦截，由 WORKING toggle。
- 查询语义：判断"屏幕是否点亮"用 `ThumCam_HSM_IsScreenOff()`（任意线程可调），
  判断"是否在录像"用 `IsInState`，判断"当前叶子状态"用 `GetStateName`。

> 与 SYS_SLEEP 对比：息屏轻量、唤醒快、录像继续；休眠彻底、唤醒慢、省更多电。

### SYS_SLEEP 休眠低功耗

- Enter：关闭 ISP/VENC/AAC；`hsm_set_screen_off(false)` 清息屏残留
  （背光由 `hsm_update_backlight()` 依 current=SYS_SLEEP 单点判灭）。
- Exit：按键唤醒回 `REC_GROUP`（录像域待机），重新打开 ISP 预览通路，
  `hsm_update_backlight()` 恢复背光。
- 入口：**非工作状态**无操作超时进入（停组待机/拍照模式页/设置页）；
  **工作中屏蔽**（录像中/拍照中/USB 中/回放中各自拒绝，上浮 WORKING 丢弃）。

### REC_GROUP【录像父状态：开机默认域，组本身=停录待机页】

> 产品无"全局待机页"：开机停在本组待机（WORKING INIT → REC_GROUP，组 INIT 返回
> UNHANDLED 即停组）。
> 双形态：叶子（REC_NORMAL 等）= "录像中"；组 = "OK 停录后的待机页"——
> REC_STOP 统一由组裁决 `HSM_TRAN` 回组（引擎保证目标为**激活祖先**时祖先不重
> ENTRY，收尾由叶子 EXIT 执行；组 ENTRY/EXIT 只在跨域进出时触发，域资源不抖动）。
> ISP/VPSS/3A/EIS 通路由 `WORKING` 的 ENTRY 统一保证（EXIT 不关，
> 切录像/拍照复用快起；只有切休眠/关机才关）。

- Enter：打开 AAC 音频编码；初始化 MP4 封装上下文。
- Exit：停止 AAC；关闭 MP4 句柄；释放媒体资源。
- 公共事件（组函数用 is_page = current 是否在组 区分两个形态）：
  - `MSG_REC_START`：开始录像 = 按当前工作模式落对应叶子（进入即录：普通→
    REC_NORMAL、延时→REC_TIMELAPSE、慢动作→REC_SLOW_MOTION；param 保留兼容、忽略）；
    录像中一律拒绝（组内 `!is_page` 单点 reject，切子模式须先停录）；
  - `MSG_REC_STOP`：统一由组裁决——录像中切回本组待机（收尾由叶子 EXIT 统一
    执行，组不重 ENTRY）；停组态重复停止忽略；
  - `MSG_MODE_SELECT`：模式选择 = 切"模式页"，不执行动作——录像族（普通/延时/
    慢动作）停/留本组待机换角标，拍照族→拍照组待机，回放/设置→页面；
    录像中一律拒绝（组内 `!is_page` 单点 reject）；
  - `MSG_SLEEP_TIMEOUT`：录像中 UNHANDLED 拒绝（WORKING 丢弃）；
    停组态直接 `HSM_TRAN(&sys_sleep_state)`；
  - `MSG_SAVER_TIMEOUT`：UNHANDLED 上浮 WORKING 统一置 screen_off 信号——
    息屏不打断录像（纯标志 + 背光单点，零 EXIT/ENTRY）；
  - `MSG_SD_REMOVE`：UNHANDLED 交 WORKING 统一停机；
  - `MSG_USB_INSERT`：停组态直接切 USB 域；录像中上浮 WORKING（先停业务再切）；
  - `MSG_PHOTO_SNAP` / `MSG_PHOTO_DELAY`：录像中拒绝；停组态切拍照域
    （单拍进入即拍一张 / 进入倒计时）。

#### REC_NORMAL 普通录像（唯一支持预录）

- Enter：读取配置（分辨率/编码格式、**循环/分段参数**、重力旋转）；
  启动主码流 VENC；初始化**预录制环形缓存**；启动 MP4 分片/循环封装。
- Exit：停止编码；结束 MP4 写入；回收预录缓存。
- 内部消息：`MSG_REC_SEGMENT_DONE` 分段完成 → 关当前段、开新段（循环录制）。

> 预录制/分段/循环的**具体业务逻辑放在媒体模块**，状态机只负责
> "开始预录"（Enter 触发）、"停止预录"（Exit 触发）和分段完成消息。

#### REC_TIMELAPSE 延时缩时录像（无预录）

- Enter：加载缩时间隔；配置 ISP 帧抽取；修改时间戳逻辑；启动 MP4 封装；
  录像文件跟随重力旋转。
- Exit：停止编码，完成缩时 MP4 输出。

> 时间戳修改业务逻辑放媒体工作队列，**不要阻塞 HFSM 线程**，状态机仅控制启停。

#### REC_SLOW_MOTION 慢动作录像（无预录）

- Enter：Sensor 切换高帧率（1080P-60/120fps）；配置 VENC；
  业务层做时间戳压缩实现慢放；录像文件跟随重力旋转。
- Exit：关闭高帧率模式，恢复预览帧率。

### PHOTO_GROUP【拍照父状态】

- Enter：初始化 JPEG 抓拍相关资源。
- Exit：释放抓拍临时资源。
- 叶子自关注：`MSG_PHOTO_DONE` 由 PHOTO_SINGLE 处理——收尾后 `HSM_TRAN` 回组
  作拍照模式页（组保持激活不重 ENTRY）；`MSG_PHOTO_SNAP` / `MSG_MODE_SELECT`
  抓拍/倒计时中一律拒绝（组内 `!is_page` 单点 reject），停组态由组直接处理
  （SNAP → 单拍页进入即拍）；
- `MSG_MODE_SELECT`：模式选择 = 切"模式页"，不执行动作——拍照留本组待机
  换角标，录像族（普通/延时/慢动作）→录像组待机，回放/设置→页面；
- `MSG_SLEEP_TIMEOUT`：拍照中（抓拍/倒计时）UNHANDLED 拒绝（WORKING 丢弃）；
  拍照模式页（停组态）直接 `HSM_TRAN(&sys_sleep_state)`。

#### PHOTO_SINGLE 普通单拍

- Enter：触发 Snapshot，取 ISP YUV 编码 JPEG 写入 SD 卡，`MSG_PHOTO_DONE` 收尾后回组待机。

#### PHOTO_DELAY 倒计时定时拍照

- 入口：`MSG_PHOTO_DELAY` 从录像模式页/拍照模式页进入（param = 秒，0 用已配置值）。
- Enter：启动倒计时软件定时器；倒计时结束触发 Snapshot 抓拍。
- 倒计时期间收到快门/取消意图（`MSG_PHOTO_SNAP` / `MSG_PHOTO_DELAY_CANCEL`）
  → **取消倒计时**，收尾回组作拍照模式页；重新倒计时由 UI 再发
  `MSG_PHOTO_DELAY`（PHOTO_GROUP 分派）。
- 倒计时期间允许息屏（`MSG_SAVER_TIMEOUT` 上浮 WORKING 置 screen_off 信号；
  tick 推送只看状态不看背光，倒计时不会被冻结）。

> 拍照属瞬时动作，拍完立刻回组待机（拍照模式页），符合拇指相机使用习惯。

### PLAYBACK 文件回放

- Enter：关闭 VENC；初始化解码器；读取 SD 相册列表；解码 JPEG/MP4 输出 LCD；
  **关闭重力画面旋转（回放不需要旋转）**。
- Exit：销毁解码器资源，释放内存，回到 REC_GROUP（录像域待机）。
- 事件：上下翻页**循环翻页**（最后一个再翻 → 第一个）；删除文件；
  `MSG_PAGE_BACK`（param = 恢复的拍摄模式）退出回预览。

### SETTING_MENU 设置菜单

- Enter：UI 切换设置页面（设置页仅从停组待机/拍照模式页进入，无录制中场景）；
  不建背光/息屏逻辑（screen_off 信号统一管理）。
- Exit：退出菜单回 REC_GROUP（录像域待机）。
- `MSG_SLEEP_TIMEOUT`：设置页非工作状态 → `HSM_TRAN(&sys_sleep_state)`
  （超时进休眠，唤醒后回录像域待机）。

> **重要原则：菜单只修改内存配置，不直接操作 ISP/VENC 硬件；配置在进入
> 录像/预览的 Enter 中加载生效。** 例：修改分辨率仅写全局配置结构体，
> 真正改变编码参数是 REC_NORMAL 的 Enter。

### USB_GROUP【USB 插入父状态】

- 插入即**弹 UI 让用户必须选择一个模式**（默认仅充电）；
  家族内禁止本地录像/拍照（父状态吞掉 REC/PHOTO/REMOTE 类消息）。
- 插 USB 统一规则（任意状态生效）：停止当前业务 → 切 USB_GROUP，
  由 WORKING 兜底处理；重复 `MSG_USB_INSERT` 直接忽略。
- `HSM_INIT_SIG`：默认下钻"仅充电"（安全模式，见 doc 状态树 ◆复合态标注）；
  用户选择经 `MSG_USB_MODE_SELECT` 切换到对应子状态。
- Exit：USB 拔出，回 REC_GROUP（录像域待机）。

子状态互斥三选一：

1. **USB_CHG_ONLY 仅充电**：相机完整功能可用（预览、回放、设置），只是不允许录像拍照；
2. **USB_UVC UVC 模式**：ISP 切换为 UVC 输出通路；关闭本地 VENC、SD 存储；
3. **USB_MASS_STORAGE U 盘模式**：SD 卡挂载给 USB 主机；本地禁止读写 SD 卡。

---

## 5. hsm 引擎核心 API

框架来自开源 HSM（MIT 许可证）vendored 拷贝到本目录（hsm.h + hsm.c），
零依赖，适合嵌入式。

> **上游原文件保持不动**，拷贝件相对上游的差异：① `HSM_ASSERT` 由
> while(1) 死循环改为日志输出；② ENTRY/EXIT 回调内禁跳转守卫
> （`hsm_call_state` 捕获并回滚）；③ target 为激活祖先时不重 ENTRY
> （停组待机语义）；④ `current == NULL` 空指针防护。
> 升级上游时按该清单逐条重新套用，不要整文件覆盖。

| 函数/宏 | 作用 | 我们的用法 |
|---|---|---|
| `hsm_init(&me, &init_state)` | 初始化状态机 | HFSM 线程启动时调用，从初始状态开始 |
| `hsm_dispatch(&me, &event)` | 分发事件 | HFSM 线程循环：取消息 → dispatch |
| `HSM_TRAN(&target)` | **唯一跳转宏**（退 source 链 + 进目标链） | 状态函数里 return `HSM_TRAN(...)`；**自跳转是空操作**（不发 EXIT/ENTRY） |
| `HSM_HANDLED()` | 事件已处理，不再上浮 | 子状态处理完的事件 |
| `HSM_UNHANDLED()` | 事件未处理，上浮到父状态 | 父状态屏蔽子状态事件的关键机制 |
| `HSM_ENTRY_SIG` / `HSM_EXIT_SIG` | Entry/Exit 内置信号 | 每个状态函数 switch 里处理 |
| `HSM_INIT_SIG` | 初始化信号（INIT 下钻） | 复合态返回 `HSM_TRAN(&默认子态)`（WORKING→REC_GROUP 开机停组待机、USB_GROUP 选模式）；结构组返回 `HSM_UNHANDLED()` 即停组待机 |

跳转四步、停组待机特例（target 为激活祖先）与典型调用序详见
[doc/HSM状态跳转机制.md](../../doc/HSM状态跳转机制.md)。息屏不是跳转
（`screen_off` 信号，见第 3 节），引擎只有 `HSM_TRAN` 一种跳转宏。

---

## 6. 线程模型与安全说明

```
多生产者（任意线程）                    单消费者（唯一派发线程）
ThumCam_HSM_PostEvent()  ──互斥队列──►  hsm_init() / hsm_dispatch()
ThumCam_HSM_NotifyActivity()            （hsm 引擎 current/last/screen_off 仅此线程写）
ThumCam_HSM_SetTimeouts()
```

- **消息队列**：`pthread_mutex + pthread_cond`，多生产者单消费者；队满丢弃并告警；
- **hsm 引擎**：仅在派发线程内修改，对外通过 `last_state` 快照只读（GetStateName /
  IsInState 任意线程可调）；
- **状态机初始化**：在派发线程内完成（`ThumCam_HSM_Start()` 等待初始化完成后返回），
  所有 ENTRY/EXIT 都在派发线程上下文，业务层的 Enter/Exit 钩子不会跨线程；
- **定时器变量**：均在 q_lock 内读写；
- **用户回调**：注册/注销加锁，调用时快照局部变量执行，防"注销后悬空"；
- **编译期断言**：`_Static_assert` 保证 `hsm_obj_t super` 位于结构体首地址
  （hsm 引擎按基类指针访问的强转依赖）。

注意：`state_change_cb` 在派发线程上下文执行，回调里不要做重活，
LVGL 界面刷新请 post 到 LVGL 自己的线程任务。

**状态切换通知的时序**：回调在**事件派发完成之后**触发，即目标状态的 ENTRY
已执行、旧状态的 EXIT 已收尾，回调里查询到的状态与硬件实际动作是一致的。
一次派发最多产生一次通知（开机这类"POWER_OFF → WORKING → REC_GROUP"的
连续跳转只通知一次 `POWER_OFF → REC_GROUP`）。

---

## 7. 消息速查（完整定义见 thumcam_hsm.h）

| 分类 | 消息 | 事件来源 |
|---|---|---|
| 用户意图 | MSG_MODE_SELECT（param=模式值）、MSG_PAGE_BACK（param=恢复模式）、MSG_REC_START（param 兼容保留）、MSG_REC_STOP、MSG_PHOTO_SNAP、MSG_PHOTO_DELAY（param=秒）、MSG_PHOTO_DELAY_CANCEL、MSG_PB_PREV / NEXT / DELETE（param=文件序号）、MSG_USB_MODE_SELECT（param=模式值）、MSG_CFG_UPDATE（param=(cfg_id<<16)\|value）、MSG_USER_ACTIVITY | UI 消费按键后经 eventhub 0x08 USH 域发布，hsm_event.c 翻译 |
| 原始电源键 | MSG_KEY_POWER_SHORT / LONG | input_key_ctrl → eventhub 0x02 KEY 域 → hsm_event.c |
| 定时器 | MSG_SAVER_TIMEOUT、MSG_SLEEP_TIMEOUT、MSG_AUTO_POWEROFF、MSG_DELAY_PHOTO_TICK | 派发线程轮询产生 |
| 硬件检测 | MSG_USB_INSERT / REMOVE、MSG_SD_REMOVE、MSG_BAT_LOW、MSG_OVER_TEMP | eventhub 0x01/0x04/0x07 域 → hsm_event.c 翻译 |
| 业务完成 | MSG_PHOTO_DONE、MSG_REC_SEGMENT_DONE、MSG_PRODUCT_TEST_EXIT | eventhub 0x03 MEDIA 域 → hsm_event.c 翻译 |

> 触摸（MSG_TOUCH_*）、APP 远程（MSG_REMOTE_*）、WiFi/NET（MSG_WIFI_* 等）、
> 物理按键直发（MSG_REC_KEY / PHOTO_KEY / PLAYBACK_KEY / SETTING_KEY / MODE_KEY）
> 已按新架构删除：触摸与远程指令接入时统一走 eventhub（0x08 USH / 0x05 NET 域），
> 由 hsm_event.c 翻译为与本地按键等价的意图消息，保证"录像屏蔽休眠"等全局规则一致。

**用户活动事件**：上表中的用户意图、原始电源键、硬件插拔
（USB/SD）都登记在 `is_user_activity()` 中，派发时会重置屏保/休眠/自动关机的计时。
普通按键（UP/DOWN/OK）在 KEY 域被翻译为 `MSG_USER_ACTIVITY`（无 UI 上下文的唤醒源）。
新增此类事件时必须同步登记，否则对应的超时定时器不会重新武装。

**息屏唤醒事件**：`is_screen_wake_event()` 登记的事件（USER_ACTIVITY、
MODE_SELECT、REC_START/STOP、PHOTO_SNAP、PHOTO_DELAY(_CANCEL)、
PB_PREV/NEXT/DELETE、PAGE_BACK）在 screen_off 时被派发线程拦截——只亮屏、
事件丢弃。`MSG_KEY_POWER_SHORT` 不拦截（WORKING toggle / SYS_SLEEP 唤醒裁决）；
`MSG_DELAY_PHOTO_TICK` 不算活动（息屏不冻结倒计时）。新增活动类意图时两处都要登记。

**反向事件（HSM → eventhub，UI 订阅回执）**：

| 事件 | 发布点 | 含义 |
|---|---|---|
| EVENTHUB_EV_SYS_STATE_CHANGED | notify_state_change | 状态切换（payload=目标状态名字符串） |
| EVENTHUB_EV_SYS_MODE_CHANGED | hsm_set_work_mode（模块内部，见 hsm_internal.h） | 工作模式变化（arg1=模式值） |
| EVENTHUB_EV_SYS_CFG_CHANGED | MSG_CFG_UPDATE 处理 | 配置变化（arg1=cfg_id，arg2=值） |
| EVENTHUB_EV_SYS_OP_REJECTED | 各状态屏蔽/拒绝分支 | 意图被拒（arg1=USH 事件 ID，payload=原因） |

---

## 8. 使用示例

```c
#include "thumcam_hsm.h"

static void on_state_change(const char *from, const char *to)
{
    /* 在 GUI 自己的线程里刷新页面，这里只 post 任务 */
    gui_post_state_change(from, to);
}

int main(void)
{
    /* 可选：启动前配置定时器（ms），0=禁用；不配置则用默认值
     * 屏保30s / 休眠60s / 自动关机禁用 */
    ThumCam_HSM_SetTimeouts(30 * 1000, 60 * 1000, 0);
    ThumCam_HSM_SetDelayPhotoSeconds(3);
    ThumCam_HSM_RegisterStateChangeCb(on_state_change);

    if (ThumCam_HSM_Start() != 0)
        return -1;

    /* ... 各事件生产者线程启动，例如按键线程： ... */
    /* ThumCam_HSM_PostEvent(MSG_KEY_POWER_SHORT, NULL, 0);   // 开机 */

    /* ... 收到关机完成通知后 ... */
    ThumCam_HSM_Stop();
    return 0;
}
```

投递带值事件（payload 值拷贝入队，调用返回后原缓冲即可释放）：

```c
int v = THUMCAM_USB_UVC;
ThumCam_HSM_PostEvent(MSG_USB_MODE_SELECT, &v, sizeof(v));
```

> e->param 仅在状态函数本次派发期间有效（指向队列节点值拷贝），状态函数
> 要留存必须当场拷贝；字符串/多字段一律走定长结构体值拷贝，禁止传裸指针。

---

## 9. 如何新增状态

以"新增直播状态 LIVE"（挂在 WORKING 下）为例：

1. `thumcam_hsm.h`：extern 声明 `extern hsm_t live_state;`；
2. `hsm_states_*.c`：定义状态对象并实现状态函数：

   ```c
   static HSM_RET_T live_state_func(hsm_obj_t *me, hsm_event_t *e)
   {
       (void)me;
       switch (e->sig)
       {
           case HSM_ENTRY_SIG: /* TODO(业务层): 开直播推流 */ return HSM_HANDLED();
           case HSM_EXIT_SIG:  /* TODO(业务层): 停推流 */     return HSM_HANDLED();
           default:            return HSM_UNHANDLED();
       }
   }
   hsm_t live_state = { .name = "LIVE", .parent = &working_state,
                        .state_func = HSM_STATE_FUNC(live_state_func) };
   ```

3. 在需要进入的位置 `return HSM_TRAN(&live_state);`（如 REC_NORMAL 的某个入口事件）；
4. 若是新消息：`thumcam_hsm.h` 的 `thumcam_msg_e` 中新增 ID
   （若需计为用户活动，同步在 thumcam_hsm.c 的 `is_user_activity()` 中登记）；
5. 若新状态是"息屏类"轻量开关，**不要建状态**：用 `screen_off` 标志 +
   `hsm_update_backlight()` 背光单点（见第 3 节）；确需双形态（如录像中/停组
   待机）用"组 + 叶子"模型，组本身作待机页（INIT 返回 UNHANDLED 停组）。

---

## 10. 编译

```bash
cd icamera/ThumbCamSrc/StateMachine
make release PRODUCT_TYPE=P3MU     # 产出 libstatemachine.a 安装到 ../lib_${TYPE}-static/${PRODUCT_TYPE}/
make debug   PRODUCT_TYPE=P3MU
make clean   PRODUCT_TYPE=P3MU
```

纯 C 模块，无第三方依赖；交叉工具链与编译选项由 `../common.mak` 统一提供。

---

## 11. 框架移植注意点

1. `hsm_event_make()` 内部用 static 缓存，仅限派发线程使用（框架内已保证），
   业务多线程投递一律走 `ThumCam_HSM_PostEvent()`；
2. `HSM_ASSERT` 已从原版 `while(1)` 死循环改为日志输出；如需接入
   DVR_SDK 日志模块，可在编译选项覆盖该宏；
3. 模块日志统一走 `HSM_ERR`、`HSM_WARN`、`HSM_INFO`、`HSM_DBG` 等宏
4. 屏保/休眠/自动关机超时事件由派发线程每轮循环轮询产生（200ms tick），
   **按"截止时刻"周期性重投**：到点投递一次，若被当前状态拒绝（如录像态
   拒绝休眠），下一个周期会自动重新武装，不会出现"定时器被拒绝一次后永久
   静默、设备再也不休眠"的问题；用户活动（按键/触摸/远程/USB 插拔等）或
   `NotifyActivity()` 会把计时整体推后；
5. 倒计时拍照 tick（1s 周期）仅在当前状态为 PHOTO_DELAY 时投递；
   PHOTO_DELAY 可由 `MSG_PHOTO_DELAY` 从 REC_GROUP / PHOTO_GROUP 停组态进入
   （UI 意图触发）；
6. **ENTRY/EXIT 回调里禁止发起状态跳转**（`HSM_TRAN` 等）。引擎会检测并
   断言告警，同时回滚 `current/last`，但正确做法是让 Enter/Exit 只做
   资源准备与释放，状态切换交给事件处理函数；
7. 状态机内部只维护一个 `current`，兄弟状态天然互斥；若业务上需要"两个模式
   同时存在"（如息屏期间录像继续），用**信号/标志**表达（`screen_off` 模式），
   不要建成叠加状态，也不要硬塞成兄弟状态；
8. **结构组可作 `HSM_TRAN` 目标**：目标是激活祖先时引擎不重 ENTRY、INIT 不发
   （组返回 UNHANDLED 即停组），current 停在组作待机页；
9. **自跳转语义**：`HSM_TRAN()` 到当前状态是空操作（不发送 EXIT/ENTRY），
   与经典 HSM 的"退出再重入"不同；需要重置业务场景请先跳到中间状态；
10. **状态查询**：`ThumCam_HSM_GetStateName()` 返回当前叶子状态名；
    `ThumCam_HSM_IsInState()` 只匹配当前叶子链（无叠加态）；
    判断"屏幕是否点亮"用 `ThumCam_HSM_IsScreenOff()`。

### ThumCam_HSM_DumpInfo（诊断输出，RShell `hsminfo` 命令入口）

线程安全输出状态机运行诊断：启动/运行标志、消息队列水位（q_count/64）、
当前叶子状态与 screen_off 息屏标志、所属状态组、工作模式、系统定时器配置、
全部配置项当前值。打印回调由调用方注入（RShell 经 OPEN 通道转发控制台），
传 NULL 走模块日志：

```c
ThumCam_HSM_DumpInfo(my_print); /* 或 ThumCam_HSM_DumpInfo(NULL) 走 LOG_MODULE_HSM */
```

### ThumCam_HSM_IsScreenOff（息屏判断，任意线程可调）

    返回 `screen_off` 标志（atomic 读）。UI 判断"屏幕是否点亮"用它；
    判断业务态用 `GetStateName` / `IsInState`。
