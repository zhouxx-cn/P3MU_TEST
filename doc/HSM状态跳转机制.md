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
└── WORKING            ◆复合态 · INIT → IDLE_PREVIEW
    │
    ├── IDLE_PREVIEW   ★默认子态（常态，开机终点）
    │
    ├── SCREEN_DARK_GROUP  ◇结构组（背光亮灭单点管理：ENTRY 灭 / EXIT 亮）
    │   ├── SCREEN_SAVER   ●叶子 · 叠加态（TRAN_KEEP 进 / RESUME 出）
    │   └── SYS_SLEEP      ●叶子 · 休眠
    │
    ├── PLAYBACK       ●叶子 · 回放
    ├── SETTING_MENU   ●叶子 · 设置
    │
    ├── PHOTO_GROUP    ◇结构组（无 INIT，仅 ENTRY/EXIT 通道）
    │   ├── PHOTO_SINGLE     ●叶子
    │   └── PHOTO_DELAY      ●叶子
    │
    ├── REC_GROUP      ◇结构组（无 INIT，仅 ENTRY/EXIT 通道）
    │   ├── REC_NORMAL       ●叶子
    │   ├── REC_TIMELAPSE    ●叶子
    │   └── REC_SLOW_MOTION  ●叶子
    │
    └── USB_GROUP      ◆复合态 · INIT → USB_CHG_ONLY
        ├── USB_CHG_ONLY     ★默认子态（安全模式）
        ├── USB_UVC          ●叶子
        └── USB_MASS_STORAGE ●叶子
```

三类节点的引擎行为差异：

| 节点类型 | 树上标志 | ENTRY/EXIT | INIT | 能否作 HSM_TRAN 目标 |
|---|---|---|---|---|
| 叶子 ● | 无子状态 | 有 | **不写**（default UNHANDLED 即可） | 能 |
| 复合态 ◆ | 有子状态且要自动落默认子态 | 有 | **必须写**，返回 `HSM_TRAN(&默认子态)` | 能（触发下钻） |
| 结构组 ◇ | 有子状态但只作归类/通道 | 有 | **不写**，也**不该被**直接跳转 | 不（全工程无此用法） |

> 全工程仅两处 INIT：`working_state`（[hsm_states_sys.c L134](../icamera/ThumbCamSrc/StateMachine/hsm_states_sys.c)）
> 与 `usb_group_state`（[hsm_states_usb.c L26](../icamera/ThumbCamSrc/StateMachine/hsm_states_usb.c)）。

---

## 3. 引擎跳转四步（hsm_tran_ex）

一次 `HSM_TRAN(&target)` 之后，引擎按固定四步执行（[hsm.c L151-234](../icamera/ThumbCamSrc/StateMachine/hsm.c)）：

```
source = me->last（旧状态）   target = me->current（新状态）

第 1 步  求边界     lca_in = hsm_lca(origin, target)      ← origin = saved ?: source
第 2 步  退出链     source链 ∪ saved链，去掉仍属于目标链的状态，
                    按"深→浅"排序，逐个发 HSM_EXIT_SIG     ← 先子后父；随后 saved = NULL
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

| 宏 | 副作用（对 `me`） | 引擎模式 | 典型场景 |
|---|---|---|---|
| `HSM_TRAN(t)` | `last=current; current=t` | `TRAN_NORMAL`：退源链+进目标链 | 一切常规切换 |
| `HSM_TRAN_KEEP(t)` | `saved = saved ?: current;` 再同上 | `TRAN_KEEP`：**跳过整个退出块**，零 EXIT | 进屏保等叠加态，业务不中断 |
| `HSM_RESUME()` | `last=current; current=saved; saved=NULL` | `TRAN_RESUME`：只退叠加态链，**不重发 ENTRY** | 从屏保唤醒回业务态 |

> 已在叠加态中再次 `HSM_TRAN_KEEP` 不会覆盖 `saved`（保留原业务链）；
> 无叠加态时误调 `HSM_RESUME()` 引擎断言告警并保持原状态，不会崩溃。

---

## 5. 典型路径的调用序列

### 例 1 · 同父兄弟：开始录像

```
IDLE_PREVIEW --HSM_TRAN(&rec_normal_state)--> REC_NORMAL

  EXIT  : IDLE_PREVIEW
  ENTRY : REC_GROUP → REC_NORMAL        ← 结构组先 ENTRY，叶子后 ENTRY
  INIT  : REC_NORMAL（叶子，无 INIT 分支，下钻即止）

LCA = WORKING：不退不进
```

### 例 2 · 跨组切换：录像中切拍照

```
REC_NORMAL --HSM_TRAN(&photo_single_state)--> PHOTO_SINGLE

  EXIT  : REC_NORMAL → REC_GROUP        ← 先子后父
  ENTRY : PHOTO_GROUP → PHOTO_SINGLE    ← 先父后子（与 EXIT 镜像）
  INIT  : PHOTO_SINGLE（叶子）

LCA = WORKING：不退不进；两组的公共祖先零回调
```

### 例 3 · 进入复合态：插入 USB（INIT 下钻）

```
IDLE_PREVIEW --HSM_TRAN(&usb_group_state)--> USB_GROUP

  EXIT  : IDLE_PREVIEW
  ENTRY : USB_GROUP                     ← "弹模式选择 UI"在这一步
  INIT  : USB_GROUP 返回 TRAN(&usb_chg_only_state)   ← 下钻！
  ENTRY : USB_CHG_ONLY                  ← "进仅充电"在这一步
  INIT  : USB_CHG_ONLY（叶子，结束）

父态 ENTRY 先于默认子态 ENTRY，中间隔着一次 INIT
```

### 例 4 · 复合态退出：拔出 USB

```
USB_UVC --HSM_TRAN(&idle_preview_state)--> IDLE_PREVIEW

  EXIT  : USB_UVC → USB_GROUP           ← USB_GROUP 的 EXIT（停 USB 业务）在子态之后
  ENTRY : IDLE_PREVIEW
  INIT  : IDLE_PREVIEW（叶子）
```

### 例 5 · 跨大层：长按电源关机

```
REC_NORMAL --HSM_TRAN(&power_off_state)--> POWER_OFF

  EXIT  : REC_NORMAL → REC_GROUP → WORKING   ← 一路退到顶，逐级清理
  ENTRY : POWER_OFF
  INIT  : POWER_OFF（叶子）

top_state 永不退出（一切路径的公共终点）
```

### 例 6 · 屏保叠加：录像中息屏/唤醒

```
30s 无操作：
REC_NORMAL --HSM_TRAN_KEEP(&screen_saver_state)--> SCREEN_SAVER

  EXIT  : （0 次！saved = REC_NORMAL，录像链保持运行）
  ENTRY : SCREEN_DARK_GROUP → SCREEN_SAVER   ← 暗态组 ENTRY 先关背光
  INIT  : SCREEN_SAVER（叶子）

任意键唤醒：
SCREEN_SAVER --HSM_RESUME()--> REC_NORMAL

  EXIT  : SCREEN_SAVER → SCREEN_DARK_GROUP   ← 组 EXIT 后开背光
  ENTRY : （不重发！saved 链无缝续上，录像不重启）

叠加期间业务事件不丢：引擎派发时未处理事件先交 saved 链处理
```

### 例 7 · 组内互迁：屏保超时进休眠（背光不闪的关键）

```
SCREEN_SAVER --HSM_TRAN(&sys_sleep_state)--> SYS_SLEEP

  EXIT  : SCREEN_SAVER                ← 只退叠加叶子
  ENTRY : SYS_SLEEP
  INIT  : SYS_SLEEP（叶子）

LCA = SCREEN_DARK_GROUP：组的 ENTRY/EXIT 不触发，背光保持灭。
若两态同挂 WORKING（旧结构），屏保 EXIT 开灯 + 休眠 ENTRY 关灯会闪一下——
这正是暗态组存在的理由：背光作为组的状态属性，组内互迁零切换。
```

---

## 6. 三个容易踩的坑

1. **自跳转无回调**：`target == 当前状态` 时引擎直接 return（[hsm.c L176-180](../icamera/ThumbCamSrc/StateMachine/hsm.c)），
   不发 EXIT/ENTRY/INIT。要"重置场景"必须先跳到中间状态再跳回。
2. **ENTRY/EXIT 内禁止发起跳转**：`hsm_call_state()` 有断言守卫（[hsm.c L136-149](../icamera/ThumbCamSrc/StateMachine/hsm.c)），
   回调内 `HSM_TRAN` 会破坏 current/last 一致性，被引擎捕获并回滚。
3. **复合态漏写 INIT**：进入后停在父态本身，后续事件全由父态处理，子状态成为死代码。
   自查方法：开机后 `hsminfo`（RShell）查看叶子状态是否符合预期。

---

## 7. 新增状态 Checklist

- [ ] 确定树上层级：`.parent` 指向谁（决定 LCA 边界与事件上浮路径）
- [ ] **叶子**：`default: return HSM_UNHANDLED();`，不写 INIT
- [ ] **复合态**：必须写 `case HSM_INIT_SIG: return HSM_TRAN(&默认子态);`
- [ ] **结构组**：不写 INIT；不作为 `HSM_TRAN` 目标；只承载家族事件与 `ThumCam_HSM_IsInState` 判断
- [ ] 叠加态：入口用 `HSM_TRAN_KEEP`，出口用 `HSM_RESUME()`；普通 `HSM_TRAN` 会退出 saved 业务链
- [ ] 编译后 `ar t` 确认无旧 .o 残留（本工程 `ar crD` 增量归档的已知坑，删/改源文件需重新全量构建）
- [ ] 用 `hsminfo` 验证切换后的叶子状态与回执

---

*参考：引擎逻辑与 `doc/hsm-master` 原版保持一致，仅适配改动见 [hsm.c 文件头注释](../icamera/ThumbCamSrc/StateMachine/hsm.c)。*
