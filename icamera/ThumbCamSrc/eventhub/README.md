# eventhub —— 拇指相机事件路由模块

模块间解耦与通信的统一通道。业务模块只负责"发布事件"和"订阅事件"，互不直接调用，
新增/删除业务模块不需要改动其它模块的代码。

- 事件 ID 注册表（未注册的事件不允许发布/订阅，避免各模块魔法数字撞号）
- 订阅者句柄 + 订阅 / 退订
- 同步 / 异步两种投递模式
- 每个事件保留最近一次历史数据（供迟到的订阅者查询当前状态）
- 全局使能开关

---

## 1. 目录结构

```
eventhub/
├── eventhub.h          对外唯一接口（事件 ID 生成宏、订阅者句柄、API）
├── eventhub.c          核心实现（事件表 / 订阅表 / 异步派发线程 / 事件历史）
├── eventhub_events.h   拇指相机常用事件 ID 与负载结构定义
├── eventhub_app.h      对外门面接口（统一初始化入口）
├── eventhub_app.c      对外门面实现（初始化 + 注册全部常用事件）
├── makefile            并入 ThumbCamSrc 统一构建
└── README.md           本文档
```

> 分层：业务模块 → `eventhub_app_*`（统一入口）→ `eventhub_*`（hub 核心）。
> 业务模块只调用 `eventhub_publish*` / `eventhub_subscribe` 等对外接口。

---

## 2. 快速开始

### 2.1 初始化（main 中调用一次）

```c
#include "eventhub_app.h"

int main(void)
{
    eventhub_app_init();   /* 初始化 hub + 注册全部常用事件 */
    ...
    eventhub_app_deinit(); /* 退出前反初始化 */
    return 0;
}
```

`eventhub_app_init()` 内部会注册 `eventhub_events.h` 中定义的全部常用事件，
业务侧不需要再单独注册。

### 2.2 订阅事件

```c
#include "eventhub.h"
#include "eventhub_events.h"

static eventhub_subscriber_t g_ui_sub = EVENTHUB_SUB_INVALID;

static int on_ui_event(const eventhub_event_t *event, void *user_data)
{
    (void)user_data;
    switch (event->event_id)
    {
        case EVENTHUB_EV_UI_REFRESH:
            ui_page_refresh(event->arg1);   /* arg1 = 页面 ID */
            break;
        case EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE:
            {
                const eventhub_file_info_t *info = eventhub_event_get_payload(event);
                if (info != NULL)
                {
                    printf("segment done: %s\n", info->path);
                }
            }
            break;
        default:
            break;
    }
    return 0;
}

int ui_module_init(void)
{
    if (eventhub_create_subscriber("ui", EVENTHUB_DELIVER_ASYNC, on_ui_event, NULL, &g_ui_sub) != EVENTHUB_OK)
    {
        return -1;
    }
    eventhub_subscribe(g_ui_sub, EVENTHUB_EV_UI_REFRESH);
    eventhub_subscribe(g_ui_sub, EVENTHUB_EV_MEDIA_REC_SEGMENT_DONE);
    return 0;
}
```

### 2.3 发布事件

```c
/* 无负载 */
eventhub_publish_simple(EVENTHUB_EV_MEDIA_REC_START, EVENTHUB_REC_MODE_NORMAL, 0, NULL, 0);

/* 带负载 */
eventhub_event_t ev;
eventhub_event_init(&ev, EVENTHUB_EV_MEDIA_PHOTO_DONE);
eventhub_file_info_t info;
memset(&info, 0, sizeof(info));
snprintf(info.path, sizeof(info.path), "/mnt/sd/photo_%04d.jpg", index);
info.size = 102400;
eventhub_event_set_payload(&ev, &info, sizeof(info));
eventhub_publish(&ev);
```

---

## 3. 对外接口一览

| 函数 | 说明 |
|---|---|
| `eventhub_init` / `eventhub_deinit` | hub 生命周期（`eventhub_app_*` 已封装） |
| `eventhub_register_event` | 注册事件 ID（必须先注册才能订阅/发布） |
| `eventhub_unregister_event` | 注销事件 ID，并清除所有订阅者对它的订阅 |
| `eventhub_publish` | 发布事件（同步订阅者立即回调，异步订阅者入队） |
| `eventhub_publish_simple` | 发布简单事件（arg1/arg2 + 可选负载） |
| `eventhub_create_subscriber` | 创建订阅者（名字 + 投递模式 + 回调 + 私有数据） |
| `eventhub_destroy_subscriber` | 销毁订阅者（自动退订全部事件） |
| `eventhub_subscribe` / `eventhub_unsubscribe` | 订阅 / 退订事件 |
| `eventhub_get_event_history` | 查询某事件最近一次发布的历史数据 |
| `eventhub_set_enabled` / `eventhub_get_enabled` | 全局使能 / 禁止派发 |
| `eventhub_event_init` | 清零并初始化事件结构（填入事件 ID 与时间戳） |
| `eventhub_event_set_payload` | 写入事件负载（超长自动截断） |
| `eventhub_event_get_payload` / `_mut` | 读取负载（只读 / 可写） |

返回码统一为 `EVENTHUB_OK`(0) 成功，负值失败，取值见 `eventhub.h`。

---

## 4. 事件 ID 规则

```
事件 ID = 高 8 位模块号 << 24 | 低 24 位模块内序号
```

宏 `EVENTHUB_EVENT_ID(module, index)` 生成。

模块号按业务域划分，各模块只在自己的号段内定义事件，天然不会撞号：

| 模块号 | 域 | 典型事件 |
|---|---|---|
| `0x01` | SYS | 上电、关机、休眠、屏保、低电、过温、状态/模式/配置变更、意图拒绝回执 |
| `0x02` | KEY | 按键按下 / 释放（UP/DOWN/OK + 预留 POWER，见 key 码定义） |
| `0x03` | MEDIA | 录像起停、分片完成、拍照完成、媒体错误、回放 |
| `0x04` | STORAGE | SD 卡插拔、写满、错误、文件列表变化 |
| `0x05` | NET | WiFi 连接、APP 连接、APP 指令 |
| `0x06` | UI | 界面刷新、提示 |
| `0x07` | DEVICE | USB 插拔与模式、电池电量、温度 |
| `0x08` | USH | 用户意图（UI → HSM 单向业务语义：模式/快门/回放/USB/配置/活动） |

**主链路事件流（新架构，见 doc/UI和HSM通信架构.md）**：

```
input_key_ctrl(SystemCtrl) ── 0x02 KEY_PRESSED/RELEASED ──┐
                                                          ├─→ UI 订阅 KEY（LVGL 输入）
                                                          │   UI 消费后发布 0x08 USH 意图
hsm_event.c(StateMachine) ◄── 0x08 USH + 0x02 POWER + 硬件/媒体域 ──→ HSM 裁决
                                                          │
UI ui_cam 订阅 0x01 SYS 回执（STATE/MODE/CFG_CHANGED/OP_REJECTED）←─┘
```

USH 域关键约定（与 UI-HSM-事件全量清单.md 对齐，有裁剪）：
- 全部 15 类配置项合并为一条 `EVENTHUB_EV_USH_CFG_UPDATE`（arg1=EVENTHUB_CFG_*，arg2=值）；
- 电源键不走 USH（无 UI 上下文，直接在 KEY 域消费）；
- 工作模式/USB 模式/配置项 ID 的取值统一在本头文件定义
  （`EVENTHUB_WORK_MODE_*` / `EVENTHUB_USB_MODE_*` / `EVENTHUB_CFG_*`），
  UI（`ui_work_mode_t` 等）与状态机（`thumcam_work_mode_e` 等）三方数值严格对齐。

新增事件的步骤：

1. 在 `eventhub_events.h` 增加 `#define EVENTHUB_EV_XXX EVENTHUB_EVENT_ID(EVENTHUB_MODULE_YYY, n)`；
2. 在 `eventhub_app.c` 的 `g_event_table[]` 增加 `{EVENTHUB_EV_XXX, "域.名称"}`；
3. 业务侧即可 `eventhub_subscribe` / `eventhub_publish`。

---

## 5. 线程模型

```
   发布者线程（任意业务线程）                 hub 派发线程（唯一）
   ┌──────────────────────────┐          ┌──────────────────────┐
   │ eventhub_publish()       │          │ 取出队列项            │
   │  ├─ 记录事件历史          │  入队     │ 校验订阅者仍有效       │
   │  ├─ SYNC 订阅者：锁外直接 │ ───────► │ 逐个调用回调           │
   │  │   在本线程回调         │          │                      │
   │  └─ ASYNC 订阅者：入队     │          │                      │
   └──────────────────────────┘          └──────────────────────┘
```

关键约束（实现中已保证）：

1. **回调期间不持有 hub 内部锁**，所以回调里可以再次 `eventhub_publish()`，不会死锁。
2. **异步队列满时返回 `EVENTHUB_ERR_QUEUE_FULL`** 并打印告警，不会静默丢弃；
   相机上"电源 / 按键 / 卡异常"类事件不允许丢，调用方需自行决定重试或降级。
3. **订阅者销毁与回调互斥**：`eventhub_destroy_subscriber()` 在该订阅者的回调执行中
   会返回 `EVENTHUB_ERR_BUSY`；禁止在回调里销毁自己。
4. **订阅者句柄带世代号**（`index + generation`），槽位复用后旧句柄自动失效，
   误用返回 `EVENTHUB_ERR_NOT_FOUND`。
5. **全部容量固定、运行期无动态内存分配**：事件表 64 项、订阅者 16 个、
   单订阅者最多订阅 32 个事件、异步队列深度 32、负载上限 512 字节。

---

## 6. 同步 vs 异步投递

| 模式 | 回调执行位置 | 适用场景 |
|---|---|---|
| `EVENTHUB_DELIVER_SYNC` | 发布者线程 | 需要立刻拿到处理结果的链路；回调必须短小、不阻塞 |
| `EVENTHUB_DELIVER_ASYNC` | hub 派发线程 | 绝大多数业务场景（推荐默认） |

异步模式下所有订阅者共享同一条队列，因此**事件顺序在所有异步订阅者之间是一致的**。

---

## 7. 负载与生命周期

- 负载为定长 512 字节数组，`eventhub_publish()` 内部完成拷贝，
  返回后调用方即可立即释放自己的缓冲区，**无所有权问题**。
- 回调中的 `event` 指针**仅在回调期间有效**，不要跨回调保存；
  需要长期保存的数据请自行复制。
- 超过 512 字节的数据（如大文件内容）不要走负载，
  改为在 `arg1` / `arg2` 中传递索引或指针，由业务侧保证所指对象生命周期。

---

## 8. 编译与测试

### 8.1 模块编译

```bash
cd icamera/ThumbCamSrc/eventhub
make release PRODUCT_TYPE=P3MU     # 产出 libeventhub.a 安装到 ../lib_${TYPE}-static/${PRODUCT_TYPE}/
make clean   PRODUCT_TYPE=P3MU
```

顶层 `ThumbCamSrc/makefile` 的 `MODS` 已包含 `eventhub`，整包构建会自动带上本模块。

---

## 9. 当前接入点（已落地）

| 位置 | 角色 | 订阅 / 发布 |
|---|---|---|
| `SystemCtrl/input_key_ctrl.c` | 按键事件源 | 发布 `KEY_PRESSED` / `KEY_RELEASED`（扫描/消抖/长按） |
| `UI/ui_input/ui_input_key.c` | UI 输入桥 | 订阅 `KEY_PRESSED` / `KEY_RELEASED` → ui_msgq → LVGL |
| `UI/ui_menu/ui_cam.c` | UI 瘦控制器 | 发布 0x08 USH 意图；订阅 0x01 SYS 回执 + MEDIA/STORAGE |
| `StateMachine/hsm_event.c` | HSM 事件桥 | 订阅 USH + KEY(电源) + SYS/STORAGE/DEVICE + MEDIA → MSG_* |
| `StateMachine/thumcam_hsm.c` | 状态机 | 发布 `SYS_STATE_CHANGED`（状态切换） |
| `StateMachine/thumcam_states.c` | 状态机 | 发布 `SYS_MODE_CHANGED` / `SYS_CFG_CHANGED` / `SYS_OP_REJECTED` |

接入原则：**状态机只产生与裁决事件，UI 只消费事件回执**，
两者之间不再直接互相调用，避免 UI 刷新逻辑渗进业务状态机。
