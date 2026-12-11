# HSM 状态跳转机制详解（EXIT / ENTRY / INIT 调用序）

> 本文回答一个问题：**状态切换时，各状态的 `HSM_EXIT_SIG` / `HSM_ENTRY_SIG` / `HSM_INIT_SIG` 以什么顺序被调用**。
> 状态的业务职责与事件清单见 [StateMachine/README.md](../icamera/ThumbCamSrc/StateMachine/README.md)；
> 事件域划分见 [UI-HSM-事件全量清单.md](UI-HSM-事件全量清单.md)。
> 引擎代码：[StateMachine/hsm.c](../icamera/ThumbCamSrc/StateMachine/hsm.c)（跳转核心 `hsm_tran_ex()`），
> 跳转宏：[StateMachine/hsm.h](../icamera/ThumbCamSrc/StateMachine/hsm.h)。

---

## 1. 三个术语

| 术语 | 含义 |
|---|---|
| **运行链** | 当前叶子状态沿 `.parent` 一路到 `top_state` 的整条链。如录像中：`REC_NORMAL → REC_GROUP → WORKING → top_state`。这些状态都"活着"，事件会沿链上浮 |
| **LCA** | 源链与目标链的**最近公共祖先**。是跳转的分界线：LCA 及其所有祖先在切换中**既不 EXIT 也不 ENTRY**，保持运行 |
| **进入链 chain[0]** | 本轮要真正进入的状态集合。`chain[0]` 恒等于 `HSM_TRAN` 的 target（最内层），`chain[1..]` 是它的父/祖。INIT 只发给 `chain[0]` |

---

## 2. 状态树全景（含 INIT 标注）

```
top_state（根：永不退出，吞掉一切未处理事件，无 ENTRY/EXIT 副作用）
│
├── POWER_OFF          ●叶子 · 上电初始态
├── PRODUCT_TEST       ●叶子 · 产测初始态
└── WORKING            ◆复合态 · INIT → REC_GROUP（开机停组待机）
    │
    ├── SYS_SLEEP      ●叶子 · 休眠（真状态；息屏不是状态，见下方说明）
    │
    ├── PLAYBACK       ●叶子 · 回放
    ├── SETTING_MENU   ●叶子 · 设置
    │
    ├── PHOTO_GROUP    ◇结构组（INIT→UNHANDLED 即停组；ENTRY/EXIT 通道）
    │   ├── PHOTO_SINGLE     ●叶子
    │   └── PHOTO_DELAY      ●叶子
    │
    ├── REC_GROUP      ◇结构组（INIT→UNHANDLED 即停组；开机/停录后停在组作待机页）
    │   ├── REC_NORMAL       ●叶子（停录收尾由 EXIT 统一执行）
    │   ├── REC_TIMELAPSE    ●叶子
    │   └── REC_SLOW_MOTION  ●叶子
    │
    └── USB_GROUP      ◆复合态 · INIT → USB_CHG_ONLY
        ├── USB_CHG_ONLY     ★默认子态（安全模式）
        ├── USB_UVC          ●叶子
        └── USB_MASS_STORAGE ●叶子
```

**树状图（图形版，[hsm_tree.png](hsm_tree.png)）**：

![HSM 状态机树状图](hsm_tree.png)

> **屏保是信号不是状态**：息屏只是 `screen_off` 标志（`g_hfsm.screen_off`），
> 背光由 `hsm_update_backlight()` 单点控制（灭 = `screen_off` 或 current∈{SYS_SLEEP, POWER_OFF}），
> 不进状态机树——息屏/亮屏**零 EXIT/ENTRY**，业务链不中断：
> - 30s 无操作（`MSG_SAVER_TIMEOUT`）→ 事件上浮 WORKING 统一 `hsm_set_screen_off(true)`；
> - 任意活动事件唤醒 → 派发线程翻转标志并**丢弃该事件**（只亮屏，不重放业务语义）；
> - `SYS_SLEEP` 仍是真状态（非工作状态超时进入：停组待机/拍照模式页/设置页）。
> 勿再把息屏建成状态、勿往引擎加 `HSM_TRAN_KEEP` / `HSM_RESUME` 之类的魔改。

三类节点的引擎行为差异：

| 节点类型 | 树上标志 | ENTRY/EXIT | INIT | 能否作 HSM_TRAN 目标 |
|---|---|---|---|---|
| 叶子 ● | 无子状态 | 有 | **不写**（default UNHANDLED 即可） | 能 |
| 复合态 ◆ | 有子状态且要自动落默认子态 | 有 | **必须写**，返回 `HSM_TRAN(&默认子态)` | 能（触发下钻） |
| 结构组 ◇ | 有子状态但只作归类/通道 | 有 | **显式写** `HSM_INIT_SIG → HSM_UNHANDLED()`（即停组） | 能（停组待机：祖先不重 ENTRY，REC_GROUP/PHOTO_GROUP 停录/拍完回组） |

> 全工程仅两处 INIT 下钻（返回 `HSM_TRAN`）：`working_state`（[hsm_states_sys.c](../icamera/ThumbCamSrc/StateMachine/hsm_states_sys.c)）
> 与 `usb_group_state`（[hsm_states_usb.c](../icamera/ThumbCamSrc/StateMachine/hsm_states_usb.c)）；
> `rec_group_state` / `photo_group_state` 显式写 INIT→UNHANDLED 表示停组待机。

---

## 3. 引擎跳转四步（hsm_tran_ex）

一次 `HSM_TRAN(&target)` 之后，引擎按固定四步执行（[hsm.c](../icamera/ThumbCamSrc/StateMachine/hsm.c) 的 `hsm_tran_ex()`）：

```
source = me->last（旧状态）   target = me->current（新状态）

第 1 步  求边界     lca_in = hsm_lca(source, target)
                    特例：target 是 source 的激活祖先（如子状态回父组待机）时
                    lca_in 提为 target —— 祖先已激活不重 ENTRY（UML 语义），
                    进入链为空、INIT 不发，current 停在祖先
第 2 步  退出链     source 链去掉目标链（target 本身及其祖先）的状态，
                    自底向上逐个发 HSM_EXIT_SIG            ← 先子后父
第 3 步  进入链     从 target 沿 parent 上溯到 lca_in（不含）压入 chain[]，
                    再从数组尾往头发 HSM_ENTRY_SIG          ← 先父后子，chain[0] 最后收到
第 4 步  下钻       只对 chain[0] 发 HSM_INIT_SIG；
                    若返回 HSM_RET_TRAN → 递归回第 1 步（INIT 下钻）
```

要点：

- **EXIT 深→浅，ENTRY 浅→深，互为镜像**——父子状态的资源天然"子先退、子后建"，配对成立；
- **每轮 INIT 只有一个**，且父/祖先一律不收；第二段下钻由 INIT 的返回值驱动；
- **全程同步**：上述所有回调都在派发线程单次 `hsm_dispatch()` 内完成，返回后才发布状态快照与 `EVENTHUB_EV_SYS_STATE_CHANGED`。

---

## 4. 跳转宏对照（hsm.h）

| 宏 | 副作用（对 `me`） | 引擎行为 | 典型场景 |
|---|---|---|---|
| `HSM_TRAN(t)` | `last=current; current=t` | 退 source 链 + 进目标链（四步） | 一切切换，含停组待机（target 取激活祖先） |

> 只有这一个跳转宏。屏保息屏不是跳转（纯 `screen_off` 标志，见 §2），
> 唤醒也不需要宏（派发线程拦截活动事件亮屏）。

---

## 5. 典型路径的调用序列

### 例 1 · 同父兄弟：倒计时完成切单拍

```
PHOTO_DELAY --HSM_TRAN(&photo_single_state)--> PHOTO_SINGLE

  EXIT  : PHOTO_DELAY
  ENTRY : PHOTO_SINGLE                  ← 同父兄弟，父态零回调（进入即拍）

LCA = PHOTO_GROUP：不退不进；开机路径 WORKING INIT 落 REC_GROUP 停组待机（INIT→UNHANDLED，见例 8）。
```

### 例 2 · 跨组切换：停组待机切拍照模式（停拍照组待机）

```
REC_GROUP --HSM_TRAN(&photo_group_state)--> PHOTO_GROUP

  EXIT  : REC_GROUP                     ← 跨组退出录像域（停组态无叶子）
  ENTRY : PHOTO_GROUP                   ← 进拍照域
  INIT  : PHOTO_GROUP 返回 UNHANDLED    ← 停组待机（拍照模式页），不下钻

LCA = WORKING：不退不进；两组的公共祖先零回调
（模式选择只到"模式页"不执行动作；录像中/抓拍中一律拒绝，由组内 !is_page
 单点 reject；按快门 PHOTO_SNAP 才进 PHOTO_SINGLE 进入即拍）
```

### 例 3 · 进入复合态：插入 USB（INIT 下钻）

```
REC_GROUP（停组待机） --HSM_TRAN(&usb_group_state)--> USB_GROUP

  EXIT  : REC_GROUP                     ← 跨组退出录像域（停组态无叶子）
  ENTRY : USB_GROUP                     ← "弹模式选择 UI"在这一步
  INIT  : USB_GROUP 返回 TRAN(&usb_chg_only_state)   ← 下钻！
  ENTRY : USB_CHG_ONLY                  ← "进仅充电"在这一步
  INIT  : USB_CHG_ONLY（叶子，结束）

父态 ENTRY 先于默认子态 ENTRY，中间隔着一次 INIT；LCA = WORKING
```

### 例 4 · 复合态退出：拔出 USB

```
USB_UVC --HSM_TRAN(&rec_group_state)--> REC_GROUP

  EXIT  : USB_UVC → USB_GROUP           ← USB_GROUP 的 EXIT（停 USB 业务）在子态之后
  ENTRY : REC_GROUP                     ← 进录像域（开机停组待机，不做开机即录）
  INIT  : REC_GROUP 返回 UNHANDLED      ← 停组待机，不下钻（结构组语义）
```

### 例 5 · 跨大层：长按电源关机

```
REC_NORMAL --HSM_TRAN(&power_off_state)--> POWER_OFF

  EXIT  : REC_NORMAL → REC_GROUP → WORKING   ← 一路退到顶，逐级清理
  ENTRY : POWER_OFF
  INIT  : POWER_OFF（叶子）

top_state 永不退出（一切路径的公共终点）
```

### 例 6 · 屏保息屏/唤醒（信号序列，状态零跳转）

```
30s 无操作（MSG_SAVER_TIMEOUT，任意业务态上浮到 WORKING）：
  WORKING 调 hsm_set_screen_off(true)     ← 只翻 screen_off 标志 + 背光单点判灭

  状态跳转  : （0 次！）业务链原样运行——录像中继续录，零 EXIT/ENTRY

任意活动事件唤醒（USER_ACTIVITY / REC_START / PHOTO_SNAP / PAGE_BACK …）：
  派发线程 screen_off && is_screen_wake_event → hsm_set_screen_off(false) 并丢弃事件

  状态跳转  : （0 次！）只亮屏不重放业务（对应原"唤醒事件不补发"语义）
```

### 例 7 · 停组待机超时进休眠（背光单点，不闪）

```
REC_GROUP（停组） --HSM_TRAN(&sys_sleep_state)--> SYS_SLEEP

  EXIT  : REC_GROUP
  ENTRY : SYS_SLEEP                     ← ENTRY 内 hsm_set_screen_off(false) 清息屏残留
  INIT  : SYS_SLEEP（叶子）

背光不再挂在组结构上，而是 hsm_update_backlight() 依 screen_off 与 current 单点决定
（current∈{SYS_SLEEP, POWER_OFF} 灭），任何互迁都不会闪。
（工作中不进休眠：录像中/拍照中/USB 中/回放中拒绝 `MSG_SLEEP_TIMEOUT`，上浮 WORKING 丢弃）
```

### 例 8 · 子 → 父：OK 停录回组待机（祖先不重 ENTRY）

```
REC_NORMAL（叶子无 REC_STOP 处理，事件上浮至组统一裁决）
  --REC_GROUP: HSM_TRAN(&rec_group_state)--> REC_GROUP

  EXIT  : REC_NORMAL                    ← 只退子（收尾在此统一执行）
  ENTRY : （0 次！组已激活，祖先不重 ENTRY）
  INIT  : （0 次！进入链为空，chain[0]==NULL，不发 INIT）

current 停在 REC_GROUP（组函数用 is_page = current==组 区分形态）。
反向 REC_GROUP --TRAN(&rec_normal_state)--> 开录：lca=rec_group，
只 ENTRY REC_NORMAL，组不退不进 —— 组 ENTRY/EXIT 仅在跨域进出时触发，
AAC/MP4 等域资源不随停/开抖动。
```

---

## 6. 三个容易踩的坑

1. **自跳转无回调**：`target == 当前状态` 时引擎直接 return（[hsm.c](../icamera/ThumbCamSrc/StateMachine/hsm.c) `hsm_tran_ex()` 开头），
   不发 EXIT/ENTRY/INIT。要"重置场景"必须先跳到中间状态再跳回。
2. **ENTRY/EXIT 内禁止发起跳转**：`hsm_call_state()` 有断言守卫（[hsm.c](../icamera/ThumbCamSrc/StateMachine/hsm.c)），
   回调内 `HSM_TRAN` 会破坏 current/last 一致性，被引擎捕获并回滚。
3. **复合态漏写 INIT**：进入后停在父态本身，后续事件全由父态处理，子状态成为死代码。
   自查方法：开机后 `hsminfo`（RShell）查看叶子状态是否符合预期。

---

## 7. 新增状态 Checklist

- [ ] 确定树上层级：`.parent` 指向谁（决定 LCA 边界与事件上浮路径）
- [ ] **叶子**：`default: return HSM_UNHANDLED();`，不写 INIT
- [ ] **复合态**：必须写 `case HSM_INIT_SIG: return HSM_TRAN(&默认子态);`
- [ ] **结构组**：显式写 `case HSM_INIT_SIG: return HSM_UNHANDLED();`（即停组待机）；可作 `HSM_TRAN` 目标（祖先不重 ENTRY，见例 8）；只承载家族事件与 `ThumCam_HSM_IsInState` 判断
- [ ] 息屏不要建状态：用 `screen_off` 标志 + `hsm_update_backlight()` 背光单点；活动事件唤醒由派发线程 `is_screen_wake_event` 拦截（亮屏丢事件）
- [ ] 编译后 `ar t` 确认无旧 .o 残留（本工程 `ar crD` 增量归档的已知坑，删/改源文件需重新全量构建）
- [ ] 用 `hsminfo` 验证切换后的叶子状态与回执

---

*参考：引擎逻辑与上游开源原版（github.com/Ye-Zenghui/hsm，MIT）保持一致，仅适配改动见 [hsm.c 文件头注释](../icamera/ThumbCamSrc/StateMachine/hsm.c)。*
