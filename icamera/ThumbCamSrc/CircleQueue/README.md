# CircleQueue 循环缓冲区

基于 IPC 项目共流缓冲区改造而来，用于拇指相机项目的**录像取流**及后续共流场景。

模块提供固定容量的内存循环缓冲区：生产者（venc/audin）持续写入码流，消费者（录像模块、APP 预览、UVC）按需读取。

---

## 1. 文件结构

| 文件 | 说明 |
| --- | --- |
| `include/CircleQueue.h` | 对外 C 接口、参数结构体、错误码定义 |
| `include/CQAdapter.h` | **对外适配层头文件**：生产者/消费者对接接口（自包含，仅依赖 `stdint.h`）。
| `include/DataQueue.h` | 内部实现：数据节点 `DataNode`、队列 `DataQueue`、帧类型枚举 |
| `include/User.h` | 内部实现：消费者 `User` |
| `CircleQueue.cpp` | C 接口导出层，负责加锁与句柄转换 |
| `DataQueue.cpp` | 队列核心逻辑：写入、读取、回收、清空、统计 |
| `User.cpp` | 消费者读写进度管理 |
| `CQAdapter.cpp` | 对外适配层实现：队列句柄管理、生产者写入、消费者取流 |

---

## 2. 核心概念

### 2.1 内部节点链表

```
m_listQueue    正常队列，保存当前有效的所有帧（按写入时间升序）
m_listExpired  超时队列，保存已被挤出但仍被消费者占用的节点
```

节点被挤出正常队列时，若仍被某消费者持有（引用计数 > 0），则移入 `m_listExpired` 延迟回收；消费者释放后立即释放内存。

### 2.2 节点序号（seq）

- 每个节点有单调递增的 `s32Seq`，**只增不减，从不重置**。
- 消费者通过 `m_s32SeqLast` 记录已读到的序号。
- 清空缓冲区后新写入的帧 seq 必然大于所有老消费者的 seq，因此老消费者能通过
  `m_listQueue.begin()->Seq() > pUser->Seq()` 自动判断"队列已被重置"，无缝切换到新数据流。

### 2.3 引用计数

- `GetNextNode` 命中节点时 `AddRef()`，`ReleaseNode` 时 `Release()`。
- 同一节点可被多个消费者同时持有，只有计数归零才会真正释放内存。
- 消费者**必须**在 `CircleQueue_GetData` 之后调用 `CircleQueue_ReleaseData`，否则节点无法回收。

---

## 3. 生产者契约

> 本模块对外**只有一个生产者写入入口**：`CQAdapter_AddFrame`。
> 队列内部强制以 `CQ_MODE_COPY` 工作，**内存归属规则对所有生产者统一**，不存在例外分支。

调用方（venc/audin 回调）需保证：

1. **帧类型必须准确标注**。`s32FrameType` 决定该帧是否为 I 帧，录像模块依赖它定位起始帧。
   对外可用常量（定义在 `include/CQAdapter.h`，与内部 `FrameType_t` 取值一致）：

   | 常量 | 值 | 含义 |
   | --- | --- | --- |
   | `CQ_FRAME_TYPE_ERROR` | 0x00 | 未知 |
   | `CQ_FRAME_TYPE_MAIN_I` | 0x01 | 主码流 I 帧（含 SPS/PPS/VPS） |
   | `CQ_FRAME_TYPE_MAIN_P` | 0x02 | 主码流 P 帧 |
   | `CQ_FRAME_TYPE_AUDIO` | 0x08 | 音频帧 |

2. **码流索引**。模块内只有一个音视频混排队列，用 `s32Stream` 区分音视频：

   | 常量 | 值 | 含义 |
   | --- | --- | --- |
   | `CQ_ADAPTER_STREAM_MAIN` | 0 | 主码流（视频） |
   | `CQ_ADAPTER_STREAM_AUDIO` | 1 | 音频 |

3. **时间戳**：`s64Timestamp` 为 unix 时间戳（微秒），用于生成 MP4 容器的时间戳。
   可用 `CQAdapter_MakeTimestamp(dwSec, dwUsec)` 换算（头内内联，无导出符号）。

4. **内存归属**：队列始终持有自己 `malloc` + `memcpy` 的一份副本。

   | 事项 | 约定 |
   | --- | --- |
   | 调用方传入的 `pData` | **所有权始终属于调用方**，本层在任何情况下都不会释放或修改它 |
   | 写入失败 / 模块未初始化 | 返回错误码即可，**本层不代为释放** `pData` |
   | 调用方何时可释放 | `CQAdapter_AddFrame` 返回后即可立即复用或释放该缓冲区 |

   > 采用强制 COPY 的原因：若使用 BYPASS，队列在淘汰节点时会 `free()` 调用方指针。
   > 生产者若传入基线 SDK 内部缓冲或静态缓冲，将造成堆损坏或重复释放。
   > 强制 COPY 后队列自持副本，生产者侧可安全使用静态缓冲，结构上杜绝泄漏。
   > 代价仅一次 memcpy（主码流 ~1MB/s、音频 ~8KB/s），可接受。

5. 队列**不感知生产者状态**。venc 异常退出时由录像模块自行超时退出。

---

## 4. 接口说明

### 4.1 老接口（保持不变，兼容 IPC 现有调用）

| 接口 | 说明 |
| --- | --- |
| `CircleQueue_Create` | 创建队列 |
| `CircleQueue_Destroy` | 销毁队列 |
| `CircleQueue_AddUser` | 添加消费者，**首次取流从最新一帧开始** |
| `CircleQueue_DeleteUser` | 删除消费者 |
| `CircleQueue_AddData` | 写入一帧 |
| `CircleQueue_GetData` | 读取一帧（引用计数 +1） |
| `CircleQueue_ReleaseData` | 释放一帧（引用计数 -1） |
| `CircleQueue_SetLogLevel` | 设置日志级别 |

### 4.2 新增接口（录像/预录制使用）

#### `CircleQueue_AddUserEx` — 支持起始策略

```c
typedef struct xrsCQ_USER_PARAM_EX_S
{
    CQ_USER_PARAM_S stBase;        // 通道/码流过滤条件
    CQ_START_POLICY_E enStartPolicy;// 首次取流的起始策略
    int32_t s32StartOffsetMs;      // 预录制回溯时长（毫秒）
} CQ_USER_PARAM_EX_S;
```

起始策略：

| 策略 | 含义 | 适用场景 |
| --- | --- | --- |
| `CQ_START_NEWEST` | 从最新一帧开始（等同老接口行为） | APP 预览、UVC 预览 |
| `CQ_START_LATEST_IDR` | 从缓冲区中**最近的一个 I 帧**开始顺序取流 | 普通录像 |
| `CQ_START_IDR_BEFORE_OFFSET` | 从 `[当前时刻 - s32StartOffsetMs]` 之前的**最近一个 I 帧**开始顺序取流 | 预录制录像 |

#### `CircleQueue_Clear` — 清空缓冲区

结束录像时调用，快速清空且不阻塞状态机：

- 锁内仅做链表节点搬运（O(n) 指针操作），**内存释放放在锁外**，避免长时间占用锁影响 venc 写入。
- 仍被消费者占用的节点移入超时队列，等消费者释放后回收。
- **seq 不重置**，老消费者在缓冲区重新有数据后自动切换到新数据流。
- 同时释放并重置所有消费者的当前占用与进度。

#### `CircleQueue_FlushUser` — 重置单个消费者

强制释放该消费者当前占用的节点并重置其读取进度，下次取流按其起始策略重新定位。用于录像模块中途重连。

#### `CircleQueue_GetStatus` — 查询缓冲区状态

```c
typedef struct xrsCQ_STATUS_S
{
    int32_t s32UsedSpace;   // 已占用内存（字节）
    int32_t s32TotalSpace;  // 缓冲区总容量（字节）
    int32_t s32NodeCount;   // 当前有效帧数
    int32_t s32BufferedMs;  // 缓冲区覆盖的时间长度（毫秒）
    int32_t s32HasIdr;      // 缓冲区中是否存在 I 帧
} CQ_STATUS_S;
```

---

## 5. 对外适配层 CQAdapter（推荐对接方式）

`include/CQAdapter.h` 是模块**对外的唯一入口**
屏蔽队列句柄的创建与销毁，对生产者与消费者提供成对的接口。

- 模块只维护**一个**码流缓冲区（音视频混排），不做 MJPEG 通道区分（拇指相机无此需求）。
- 内部错误码统一映射为 `CQ_ADAPTER_ERR_*`，与 `XRS_CQ_*` 解耦，调用方不必关心底层实现。

### 5.1 接口一览

对外导出符号共 11 个：

| 分类 | 接口 | 说明 |
| --- | --- | --- |
| 生命周期 | `CQAdapter_Init` | 创建码流队列（容量等参数在模块内部指定） |
| 生命周期 | `CQAdapter_DeInit` | 释放所有消费者并销毁队列 |
| 生命周期 | `CQAdapter_IsInited` | 查询初始化状态 |
| **生产者** | **`CQAdapter_AddFrame`** | **唯一的写入入口**：内部强制拷贝，调用方保留所有权 |
| 消费者 | `CQAdapter_AddUserEx` | 添加消费者（可指定 I 帧起始策略 / 预录回溯时长） |
| 消费者 | `CQAdapter_DeleteUser` | 删除消费者 |
| 消费者 | `CQAdapter_GetData` | 取一帧 |
| 消费者 | `CQAdapter_ReleaseData` | 释放一帧（与 `GetData` 成对调用） |
| 工具 | `CQAdapter_IsIFrame` | 判断帧类型是否为 I 帧 |
| 工具 | `CQAdapter_Clear` | 清空码流缓冲区 |
| 工具 | `CQAdapter_GetStatus` | 查询缓冲区状态 |

另有头内内联工具 `CQAdapter_MakeTimestamp(dwSec, dwUsec)`（秒 + 微秒 → unix 时间戳微秒），
以 `static inline` 实现，不占用导出符号。

**已删除的冗余接口**（历史版本存在，现已合并/移除）：

| 已删除接口 | 删除原因 |
| --- | --- |
| `CQAdapter_AddFrameCopy` | 与 `CQAdapter_AddFrame` 语义重复（现统一为强制拷贝） |
| `CQAdapter_OnAvData` | 视频帧零拷贝会导致队列 `free()` 基线内部缓冲（堆损坏）；帧类型归一化逻辑仅 IPC 多传感器场景需要 |
| `CQAdapter_AddUser` | 与 `CQAdapter_AddUserEx` 重复，预览场景改用 `CQ_ADAPTER_START_NEWEST` 策略 |

### 5.2 初始化

`CQAdapter_Init` **不对外接收参数**，缓冲区容量、保留时长等在 `CQAdapter.cpp` 内部指定：

```c
// CQAdapter.cpp 内部参数
const int32_t CQ_QUEUE_MAX_SIZE     = 16 * 1024 * 1024;  // 16MB，缓冲区容量上限（字节）
const int32_t CQ_QUEUE_MAX_DURATION = 10;                // 秒，缓冲区最长保留时长
// 内存模式固定为强制拷贝（队列自行分配并持有副本）
```

```c
// 系统启动
CQAdapter_Init();
```

需要调整容量时直接改 `CQAdapter.cpp` 顶部的两个常量。

**容量与时长是双上限，任意一个先到即开始淘汰队头数据**：

```
实际可回溯时长 = min(最长保留时长, 容量上限 / 码率)
```

### 5.3 生产者写入

`CQAdapter_AddFrame` 是模块对外**唯一**的写入入口：

```c
int32_t CQAdapter_AddFrame(int32_t s32Channel, int32_t s32Stream, int32_t s32FrameType,
                           const uint8_t *pData, int32_t s32DataSize, int64_t s64Timestamp);
```

调用示例：

```c
// 主码流 I 帧
CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_MAIN, CQ_FRAME_TYPE_MAIN_I,
                   pBuf, nBufLen, CQAdapter_MakeTimestamp(dwSec, dwUsec));

// 音频帧
CQAdapter_AddFrame(0, CQ_ADAPTER_STREAM_AUDIO, CQ_FRAME_TYPE_AUDIO,
                   pBuf, nBufLen, CQAdapter_MakeTimestamp(dwSec, dwUsec));
```

内部行为：

1. **强制拷贝**：队列内部 `malloc` + `memcpy` 一份副本，调用方缓冲区所有权不变。
2. **内存安全**：任何失败路径都**不会**释放或修改调用方的 `pData`。
3. **时间戳**：直接使用传入的 `s64Timestamp`（unix 微秒）。
4. **参数校验**：`pData` 为空或长度 ≤ 0 直接返回 `CQ_ADAPTER_ERR_PARAM`。

### 5.4 消费者取流

```c
CQ_ADAPTER_USER hUser = 0;

// 普通录像：从最近的 I 帧开始
CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_MAIN,
                    CQ_ADAPTER_START_LATEST_IDR, 0, &hUser);

// 预录制：从 [now - 预录时长] 之前的最近 I 帧开始
CQAdapter_AddUserEx(CQ_ADAPTER_ALL_CHANNEL, CQ_ADAPTER_STREAM_MAIN,
                    CQ_ADAPTER_START_IDR_BEFORE_OFFSET, 10 * 1000, &hUser);

CQ_ADAPTER_FRAME_S stFrame;
if (CQAdapter_GetData(hUser, &stFrame) == CQ_ADAPTER_OK) {
    // stFrame.pData 由队列持有，用完必须释放
    CQAdapter_ReleaseData(hUser);
}
```

`CQAdapter_GetData` 返回码：

| 返回码 | 含义 |
| --- | --- |
| `CQ_ADAPTER_OK` | 取到一帧 |
| `CQ_ADAPTER_ERR_NO_DATA` | 缓冲区为空 |
| `CQ_ADAPTER_ERR_TAIL` | 已读到缓冲区结尾（暂时没有新数据） |
| `CQ_ADAPTER_ERR_NO_IDR` | 按 I 帧策略定位失败（缓冲区内没有 I 帧） |

### 5.5 对接时序

```
系统启动
    └─ CQAdapter_Init()                       // 创建队列

录像开始
    ├─ CQAdapter_AddUserEx(policy, offset)    // 普通录像 / 预录制
    └─ CQAdapter_GetData() + ReleaseData()   // 循环取流

录像结束
    ├─ 停止取流 → CQAdapter_DeleteUser()
    ├─ 停止 venc 编码（必须在停止取流之后）
    └─ CQAdapter_Clear()                      // 快速清空，不阻塞状态机

系统退出
    └─ CQAdapter_DeInit()
```

---

## 6. 错误码

| 错误码 | 值 | 说明 |
| --- | --- | --- |
| `XRS_CQ_OK` | 19000 | 成功 |
| `XRS_CQ_ERR_INVALID_HANDLE` | 19001 | 队列句柄无效 |
| `XRS_CQ_ERR_INVALID_USER` | 19002 | 消费者句柄无效 |
| `XRS_CQ_ERR_TOOMUCH_USER` | 19003 | 消费者数量达上限（`CQ_MAX_USER` = 16） |
| `XRS_CQ_ERR_INVALID_PARAM` | 19004 | 参数错误 |
| `XRS_CQ_ERR_BUSY` | 19005 | 队列繁忙 |
| `XRS_CQ_ERR_USER_BUSY` | 19006 | 消费者繁忙（未释放上一帧） |
| `XRS_CQ_ERR_EMPTY` | 19007 | 缓冲区为空 |
| `XRS_CQ_ERR_NOSUCH_DATA` | 19008 | 节点不存在 |
| `XRS_CQ_ERR_OOM` | 19009 | 内存不足 |
| `XRS_CQ_ERR_TAIL` | 19010 | 已读到缓冲区结尾 |
| `XRS_CQ_ERR_NO_IDR` | **19011** | **缓冲区内未找到 I 帧**（录像起始定位失败） |
| `XRS_CQ_ERR_INVALID_STATE` | 19012 | 当前状态不允许该操作 |

---

## 7. 典型使用流程

### 7.1 普通录像

```
用户点击开始录像
    │
    ├─ venc 开始编码 → 码流持续写入 CircleQueue
    │
    ├─ CircleQueue_AddUserEx(policy = CQ_START_LATEST_IDR)
    │
    ├─ CircleQueue_GetData() 循环取流
    │     └─ 首次定位到最近的 I 帧（含 SPS/PPS/VPS），之后顺序取流
    │     └─ 非目标通道/码流的帧会被自动跳过并释放
    │
用户点击结束录像
    │
    ├─ 停止取流，CircleQueue_DeleteUser()
    ├─ 停止 venc 编码
    └─ CircleQueue_Clear()  ← 快速清空，不阻塞状态机
```

### 7.2 预录制录像

```
预录制开启 → venc 持续编码，缓冲区滚动保留最近 N 秒
    │
用户点击开始录像
    │
    ├─ CircleQueue_AddUserEx(policy = CQ_START_IDR_BEFORE_OFFSET, offset = N*1000)
    │
    ├─ 定位逻辑：
    │     ① 找到时间点 [now - N秒] 之前最近的 I 帧 → 从此开始取流
    │     ② 若缓冲区覆盖不到 N 秒（预录时长超出缓冲范围）
    │        → 回退到缓冲区内最老的 I 帧（尽力而为）
    │        → 录像模块可通过对比首帧时间戳得知实际预录长度
    │
    └─ 后续同普通录像
```

### 7.3 时序约束（重要）

**在状态机停止 venc 流之前，必须先停止录像模块的接收。**

否则 venc 停止后仍可能有数据在写入缓冲区，录像模块会取到不完整的一帧序列。

### 7.4 SPS/PPS/VPS 处理

SPS/PPS/VPS **随 I 帧一起入队**。因此从 I 帧起始取流时，MP4 封装无需额外处理头节点，
首个写入 MP4 的包即为带参数集的 I 帧。

---

## 8. 容量与预录时长估算

缓冲区**容量上限**与**最长保留时长**是两个独立的上限，任意一个先被突破即开始淘汰队头数据：

```
实际可回溯时长 = min(最长保留时长, 容量上限 ÷ 码率)
```

当前配置（见 `CQAdapter.cpp`）：容量 **16 MB**，最长保留时长 **10 秒**。

按码率对照（主码流 + 音频合计）：

| 码率 | 16 MB 容量可回溯 | 10 秒时长可回溯 | 实际生效 | 受限于 |
| --- | --- | --- | --- | --- |
| 4 Mbps | 32 s | 10 s | **10 s** | 时长上限 |
| 8 Mbps | 16 s | 10 s | **10 s** | 时长上限 |
| 13 Mbps | 10.3 s | 10 s | **10 s** | 临界点 |
| 16 Mbps | 8 s | 10 s | **8 s** | 容量上限 |
| 20 Mbps | 6.4 s | 10 s | **6.4 s** | 容量上限 |

> **13 Mbps 是分界点**：低于该码率，时长上限起作用（能回溯满 10 秒）；
> 高于该码率，容量上限起作用（回溯时长被压缩）。
> 若实测定码率高于 13 Mbps 且需要满 10 秒预录，按 `码率 × 10s × 1.2` 余量
> 调大 `CQ_QUEUE_MAX_SIZE`；反之可调小以节省内存。

> GOP 暂定 2 秒。I 帧间隔直接决定了预录制回溯的精度：
> 从 I 帧起始取流意味着实际预录时长在 `[设定值 - GOP, 设定值]` 区间内浮动。

---

## 9. 使用约束

1. 消费者数量上限 `CQ_MAX_USER` = 16。
2. `GetData` 与 `ReleaseData` 必须成对调用，未释放的节点不会被回收。
3. 同一消费者在未 `ReleaseData` 前再次 `GetData` 会返回 `XRS_CQ_ERR_USER_BUSY`。
4. 队列固定以 `CQ_MODE_COPY` 工作：队列持有自己的副本，**调用方的 `pData` 所有权始终不变**，
   任何情况下本层都不会释放或修改它；`CQAdapter_AddFrame` 返回后调用方可立即释放该缓冲区。
5. 队列不做生产者状态感知，异常退出需由上层处理。
6. 慢动作场景不考虑预录制。

---

## 10. 已知限制

- `CQ_HANDLE` / `CQ_USER` 为 `uint32_t`，仅适用于 32 位平台（交叉编译目标 ARM）。
- `CircleQueue_SetLogLevel` 尚未实现，日志级别由编译期的 `CQ_LOG_LEVEL` 宏控制。
- 消费者始终滞后生产者一个节点：队列中最后一个节点不会在本轮读出，需要下一帧入队后才被读到（IPC 原有的"倒数第二个也认为读完"逻辑，避免读端追着写端跑）。
- **时长淘汰只在有数据写入时触发**：停止编码后队列不再老化，需要调用 `CQAdapter_Clear()` 主动清空。
- **被淘汰但仍被消费者占用的节点**会移入超时队列（`m_listExpired`），待消费者 `ReleaseData` 后才真正释放内存；此时队列占用统计不下降，属于预期行为。
