# Player 回放模块设计说明

## 1. 模块定位

Player 模块负责录像文件（MP4）的回放推流：

- 从 SD 模块获取录像文件链表（`SD_GetFileList`）
- 使用 MP4 模块的 `pop_one_frame_from_sector_MP4` 逐帧解封装
- 通过 `UI_Playerstream` 回调把 H.264 裸流推送给上层 UI
- 提供回放倍数控制

依赖头文件：`SD.h`、`mp4_player.h`；不引用 Record 的业务代码，仅参考其模块框架。

## 2. 文件结构

| 文件 | 说明 |
| --- | --- |
| `Player.h` | 返回码、`PlayerFrame_t`、全部接口声明、UI 回调声明 |
| `Player.c` | 全局状态、生命周期、业务接口、pop 线程实现 |
| `Makefile` | 追加 `-I../SD -I../mp4/include` 与 `-lSD -lmp4` |

## 3. 接口与优先级

优先级：`Init > Creat > Start`，`Uninit > Destory > Stop`。

| 接口 | 行为 |
| --- | --- |
| `Player_Init` | 初始化全局状态、创建信号量、创建 pop 线程；线程初始阻塞 |
| `Player_Uninit` | 置退出标志 → post 信号量 → `pthread_join` → 关闭回放句柄、释放文件链表、销毁信号量 |
| `Player_Creat` | 初始化 `MP4PopHandle`（回放缓存资源）→ post 信号量唤醒线程 |
| `Player_Destory` | 清运行/创建标志 → post 信号量 → 关闭回放句柄释放缓存 → 释放文件链表 |
| `Player_Start` | 仅置 `g_player_running=1` 并 post 信号量 |
| `Player_Stop` | 仅置 `g_player_running=0`，不做任何释放 |
| `Player_GetVideoList` | 调用 `SD_GetFileList`，每次覆盖内部保存指针 |
| `Player_SetPlayerVideo` | 立即重置全局文件路径，关闭旧句柄，置 seek 标志 |
| `Player_SetMultiple` | 修改回放倍数（1~8） |
| `Player_PopOneFrame` | 读取一帧并输出；内部按倍数连续读帧 |
| `Player_PopstreamThead` | 40ms 周期推帧线程 |

### 优先级保障方式

- 高优先级接口只做“标志位修改 + `sem_post`”，不等待低优先级业务完成。
- `Start/Stop` 不获取回放句柄锁，不会被正在读帧的线程阻塞。
- `Player_Destory` 与读帧线程通过 `g_pop_lock` 串行化句柄关闭，避免野指针。
- `Player_Uninit` 先唤醒再 `join`，保证线程完全退出后才释放资源。

## 4. 并发与资源模型

| 资源 | 保护方式 | 生命周期 |
| --- | --- | --- |
| 生命周期标志 / 倍数 | `g_player_lock` | Init → Uninit |
| `MP4PopHandle` / 当前路径 | `g_pop_lock` | Creat → Destory |
| pop 线程 | 信号量 + `g_thread_exit` | Init → Uninit |
| SD 文件链表 | `g_player_lock` 保存指针 | GetVideoList → Uninit/Destory |
| 信号量 | `g_sem_inited` | Init → Uninit |

`Player_GetVideoList` 返回的指针仅允许在 `Uninit` / `Destory` 中释放，符合需求约束。

## 5. pop 线程模型

```
for (;;)
    sem_wait(整体阻塞)
    if (g_thread_exit) break
    while (g_player_running && g_player_created && !g_thread_exit)
        usleep(40ms)                  // 固定基础延时
        if (g_player_skip_once) continue
        path = 当前全局文件路径
        ret = Player_PopOneFrame(&frame, path)
        ret==0 -> UI_Playerstream(&frame)
        ret==1 -> 置 running=0，等待上层切换文件
        ret==2 -> 文件不存在，跳过本轮
        其它   -> 读取错误，跳过本轮
```

### Stop 后的防空转处理

- `Player_Start` 只在 `running` 由 0 变 1 的启动沿 `sem_post` 一次，避免重复 Start 累积信号量计数。
- 线程从 `sem_wait` 唤醒后若发现 `!created || !running`，先执行 40ms 节流再 `continue` 回到 `sem_wait`；
  即使信号量仍有历史残留 post，也最多 25 次/秒，不会无延时忙等。
- 实测：`Player_Stop` 后 2 秒内进程 CPU 时间增量约 0.014ms。

## 6. 倍速回放

- 全局 `g_player_multiple`（1~8）。
- 每个 40ms 周期内连续调用 `pop_one_frame_from_sector_MP4` 读取 `multiple` 帧，只把最后一帧抛给 UI。
- 读帧速率为 `multiple × 25fps`，UI 刷新周期仍为 40ms，实现 2x/4x/8x 快放。
- 若在批量读取中途遇到文件结束且已读到帧，则保留该帧，下一周期再返回结束状态。

## 7. MP4 解封装约定

调用：

```c
pop_one_frame_from_sector_MP4(&handle, 0, &buf, &size, &ftype, &key,
                              &sec, &usec, &need_seek, &need_time);
```

- 最后一个参数已由 `VipFrame` 调整为 `needTime`。
- 当前固定传 `0`，表示不依赖 `start_time`，首次打开从文件头开始定位。
- 返回码：`0` 成功、`1` 文件结束、`2` 文件不存在（不修改帧指针）、`-1` 读取错误。

## 8. 返回码

| 返回码 | 含义 |
| --- | --- |
| `PLAYER_OK (0)` | 成功 |
| `PLAYER_ERR_PARAM (-1)` | 入参非法 |
| `PLAYER_ERR_STATE (-2)` | 未 Init / 未 Creat，状态不允许 |
| `PLAYER_ERR_NOMEM (-3)` | 内存不足 |
| `PLAYER_ERR_THREAD (-4)` | 线程创建失败 |
| `PLAYER_ERR_IO (-5)` | 文件/解封装错误 |

`Player_PopOneFrame` 额外返回 `1`（文件结束）与 `2`（文件不存在）。

## 9. UI 回调

```c
int UI_Playerstream(PlayerFrame_t *p_frame);
```

- 模块内提供 `__attribute__((weak))` 空实现，保证可独立编译链接。
- 上层定义同名强符号即可覆盖。
- 也可通过 `Player_SetStreamCallback(PlayerStreamCallback_t callback)` 动态注册：
  注册后 pop 线程改为调用该函数指针；传入 `NULL` 恢复默认 `UI_Playerstream`。
- `p_frame_buffer` 指向 MP4 模块内部缓冲，仅在回调执行期间有效，UI 如需异步使用必须自行拷贝。

## 10. 测试结果（主机）

- `-Werror -Wall -Wextra 级别`编译通过。
- 生命周期：未 Creat 时 Start 返回 -2；Destory 后 Start 返回 -2；Uninit 可重复调用。
- 1x：1.2s 推送 29 帧（约 25fps）。
- 4x：0.6s 推送 15 次回调，每次消费 4 帧，等效 4 倍速。
- `Player_Stop` 重复调用无副作用，不释放任何资源。
