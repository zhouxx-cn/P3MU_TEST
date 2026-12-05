# Param —— 纯 C 参数配置模块

ThumbCam（拇指相机）软件的配置管理模块，以纯 C 重写，用于替换 IPC 老框架里的 `PAR/CConfig`（C++）。
功能语义对齐 `CConfig`，但去掉了 idvr / RNL / Authority 等老框架依赖，只依赖 `pthread` 和 `PUB/LogManager`；
标识符采用蛇形命名法（对齐 `StateMachine` 模块的 `hsm_*` 风格）。

> 载体说明：当前以 IPC 摄像头作为仿真运行平台临时模拟拇指相机，IPC 仅为仿真平台。

---

## 1. 功能

- `ini` 配置文件的加载、解析、保存、另存、备份
- 两级 `[Section] / Key=Value` 结构读写，支持 `int` / `long long` / 字符串
- 恢复默认配置（支持 flag 文件标记“不恢复项”）
- 配置升级合并（支持 flag 文件标记“需更新项”）
- 只读保护：保护文件中列出的 key 不允许被 `cfg_set_value_*` 覆盖（出厂参数锁定）
- 掉电安全落盘：先写 `.tmp` 再原子 `rename`，原文件保留为 `-bak`
- 首尾校验段（`[system]`/`dvr=idvr9000`、`[end]`/`dvr=idvr9000`）加载强校验 + 落盘自动维护（同 PAR 强校验语义）

## 2. 文件

| 文件 | 说明 |
|------|------|
| `param_api.h` / `param_api.c` | **对外配置门面（`param_*`）**：绑定并维护主配置 `Edvr.cfg`，其它模块只用它 |
| `param.h` | 底层配置引擎接口（不透明句柄 `cfg_handle_t *` + `cfg_*` 函数） |
| `param.c` | 底层引擎实现 |
| `makefile` | 并入 ThumbCamSrc 统一构建（`include ../common.mak`） |
| `MPU_PAR_API.cpp/.h` | 旧 IPC 项目参考文件（依赖 CConfig/idvr），已在 makefile 中 `EXCLUDE_SRCS` 排除，不参与构建 |

> 分层：业务模块 → `param_*`（门面，单例 + Edvr.cfg）→ `cfg_*`（引擎，ini 读写）。
> 业务模块只调用 `param_*`，不直接用 `cfg_*`，也不直接读写 Edvr.cfg 文件。

## 3. 对外门面 param_api（其它模块的唯一入口）

```c
#include "param_api.h"

/* 1) 启动阶段初始化一次：加载 Edvr.cfg（现网→备份→默认 回退链） */
param_init();

/* 2) 任意模块读写（缺失返回默认值） */
int  w = param_get_value_int("video", "width", 1920);
char name[64];
param_get_value_str("sys", "name", "thumbcam", name, sizeof(name));

param_set_value_int("video", "width", 1280);
param_set_value_str("sys", "name", "cam-01");

/* 3) 落盘到 Edvr.cfg（立即写，自动备份 Edvr.cfg-bak） */
param_save();
```

主要接口：`param_init/param_uninit`、`param_get_value_{int,long,str}`、`param_set_value_{int,long,str}`、
`param_save/param_save_no_backup`、`param_resume_default`、`param_update`、`param_load/param_save_as`、
`param_forbid_save/param_lock_bak_file/param_set_readonly_file`。路径默认取自 `PUB/global_filepath.h`
（`Edvr.cfg` / `Edvr.cfg-bak` / `Edvr.default` / `Edvr.flag`），可用编译期宏 `PAR_CFG_*` 覆盖。

## 4. 构建

随顶层一起编（产出 `libParam.a`，已在顶层 `makefile` 的 `MODS` 中）：

```sh
cd icamera/ThumbCamSrc
make release PRODUCT_TYPE=P3MU
```

单独编本模块：

```sh
cd icamera/ThumbCamSrc/Param
make
```

## 5. 快速上手（底层引擎 cfg_*）

```c
#include "param.h"

/* 独立实例：立即落盘模式 */
cfg_handle_t *cfg = cfg_new_instance();
int ret = cfg_load_file(cfg, "/mnt/mtd/config/thumbcam.ini");
/* ret == CFG_OK 正常；CFG_ERR_EMPTY_FILE 表示文件为空/新建，句柄仍可用 */

int width  = cfg_get_value_int(cfg, "video", "width", 1920);   /* 缺失返回默认值 */
char name[64];
cfg_get_value_str(cfg, "sys", "name", "thumbcam", name, sizeof(name));

cfg_set_value_int(cfg, "video", "width", 1280);
cfg_set_value_str(cfg, "sys", "name", "cam-01");
cfg_save_file(cfg);          /* 立即落盘模式：直接写盘 */

cfg_release_instance(cfg);
```

## 6. 接口速查

### 实例管理
| 接口 | 说明 |
|------|------|
| `cfg_get_instance()` | 全局单例（**标脏模式**，勿释放） |
| `cfg_new_instance()` | 独立实例（**立即落盘模式**） |
| `cfg_release_instance(h)` | 释放独立实例（对单例无效） |

### 加载 / 卸载
| 接口 | 说明 |
|------|------|
| `cfg_load_file(h, path)` | 读写加载；文件不存在则**创建空文件**并返回 `CFG_ERR_EMPTY_FILE`，加载后可写回 |
| `cfg_load_file_ro(h, path)` | 只读加载；文件不存在**不创建**返回 `CFG_ERR_FILE_NOT_EXIST`；加载后句柄**只读**（`cfg_save_file*`/`cfg_resume_def_cfg`/`cfg_update_cfg` 返回 `CFG_ERR_READONLY`），仅用于只读参考文件（如 `Edvr.default`）。内存改值与 `cfg_save_as_file` 另存仍允许 |
| `cfg_unload_file(h)` | 释放内存并解除文件绑定 |

### 读 / 写
| 接口 | 说明 |
|------|------|
| `cfg_get_value_str / Int / Long` | 读取；缺失返回默认值，**不回写文件** |
| `cfg_set_value_str / Int / Long` | 写入内存（需调用保存落盘）；受只读保护的 key 被忽略并返回 `CFG_OK` |

### 保存
| 接口 | 说明 |
|------|------|
| `cfg_save_file(h)` | 按模式保存：立即落盘 / 仅标脏 |
| `cfg_save_file_real(h, not_need_save_bak)` | 立即落盘；`not_need_save_bak=0` 时先备份 `-bak` |
| `cfg_check_if_need_save_file(h)` | 标脏模式下由应用层择机调用，统一落盘 |
| `cfg_save_as_file(h, path)` | 另存到其它文件（不改当前绑定，不备份） |
| `cfg_set_save_soon(h, b)` | 切换保存模式（1 立即 / 0 标脏） |
| `cfg_forbid_save_file(h, b)` | 禁止/解除落盘（完全恢复默认时防中间态写入） |
| `cfg_lock_bak_file(h, b)` | 锁定/解除落盘（同 PAR `LockBakFile`） |

### 恢复默认 / 升级合并
| 接口 | 说明 |
|------|------|
| `cfg_resume_def_cfg(h, def, flag)` | 恢复默认；`flag` 中值为 `1` 的 key 保留当前值。**默认文件为空时直接返回 `CFG_ERR_EMPTY_FILE`，不清空现有配置** |
| `cfg_update_cfg(h, new, flag)` | 升级合并；`flag=NULL` 全覆盖，否则仅覆盖标记为 `1` 的 key。**空 flag 文件视为“不覆盖任何项”** |

### 查询 / 只读保护 / 调试
| 接口 | 说明 |
|------|------|
| `cfg_check_section_exist / cfg_check_key_exist` | 段/键是否存在 |
| `cfg_is_changed / cfg_clear_change_flag` | 改动标记查询/清除 |
| `cfg_set_read_only_cfg_file(path)` | 设置只读保护文件（全局；`NULL` 关闭），惰性加载 |
| `cfg_print(h)` | 打印内存配置（调试） |

### 错误码
`CFG_OK` / `CFG_ERR_PARAM` / `CFG_ERR_ALLOC` / `CFG_ERR_NOT_LOADED` / `CFG_ERR_FILE_NOT_EXIST` / `CFG_ERR_OPEN_FILE` / `CFG_ERR_WRITE_FILE` / `CFG_ERR_INVALID_FORMAT` / `CFG_ERR_EMPTY_FILE` / `CFG_ERR_READONLY` / `CFG_ERR_INVALID_MARK`

## 7. 命名规范（蛇形命名法）

| 类别 | 约定 | 示例 |
|------|------|------|
| 函数（公开/内部） | 全小写蛇形，统一 `cfg_` 前缀 | `cfg_load_file`、`cfg_set_value_int`、`cfg_trim` |
| 结构体类型 | 全小写蛇形 + `_t` 后缀 | `cfg_handle_t`、`cfg_section_t`、`cfg_key_t` |
| 枚举类型 | 大写蛇形 + `_E` 后缀 | `CFG_ERROR_E` |
| 枚举常量 / 宏 | 全大写蛇形 | `CFG_OK`、`CFG_ERR_PARAM`、`CFG_INI_LINE_LEN` |
| 变量 / 结构体成员 | 全小写蛇形，不加匈牙利前缀 | `handle`、`sect_count`、`key`、`need_save` |
| 全局静态变量 | `g_` 前缀 + 小写蛇形 | `g_singleton`、`g_mtx_ro` |

## 8. ini 语法约定

- `[Section]` 为段，段内 `Key=Value` 生效；段可重复出现（**读取取第一个**）
- 整行以 `;` 或 `#` 开头为注释；**不支持行内注释与多行值**
- 键名/键值首尾空白会被去除；数值支持十进制/`0x` 十六进制（`strtol` base 0）
- 长度上限（超限在加载时判为非法格式、在 `cfg_set_value_*` 时拒绝并返回 `CFG_ERR_PARAM`）：
  - 段名、键名 ≤ 47 字节
  - 键值 ≤ 254 字节
  - 单行 ≤ 320 字节
- **首尾校验段（强校验）**：首个段必须是 `[system]` 且含 `dvr=idvr9000`，最后一个段必须是 `[end]` 且含 `dvr=idvr9000`
  - 加载时校验段缺失/不匹配返回 `CFG_ERR_INVALID_MARK`（识别掉电截断的坏文件），空文件除外（`CFG_ERR_EMPTY_FILE`，句柄仍可用）
  - 落盘时两个校验段固定在文件最前/最后并自动补齐，新增段不会排到 `[end]` 之后破坏尾标记
  - 校验段保留键 `[system]/dvr`、`[end]/dvr` 禁止写为 `idvr9000` 以外的值（`cfg_set_value_*` 返回 `CFG_ERR_INVALID_MARK`）

## 9. 两种保存模式

| 模式 | 默认归属 | `cfg_save_file` 行为 |
|------|----------|---------------------|
| 立即落盘 | `cfg_new_instance` | 直接写盘 |
| 标脏 | `cfg_get_instance` 单例 | 只置标记，由 `cfg_check_if_need_save_file` 统一落盘 |

> 与 PAR 不同，本模块**不内置后台保存线程**。标脏模式下由应用层在空闲时机调用 `cfg_check_if_need_save_file` 落盘。

## 10. 线程安全

- 每个句柄一把互斥锁，所有公开接口加锁；内部 `cfg_*` 函数约定在持锁状态调用，不反向调用公开接口
- 只读保护为全局状态，单独一把锁 `g_mtx_ro`
- 锁序固定为 **句柄锁 → `g_mtx_ro` → 只读保护句柄锁**，不存在反向获取，无死锁
- 已通过 8 线程并发压力测试与 ASan/UBSan 校验

## 11. 与 PAR / CConfig 的主要差异

| 维度 | PAR / CConfig | Param |
|------|---------------|-------|
| 语言 | C++ 类、单例 | 纯 C 不透明句柄 |
| 依赖 | idvr / RNL / Authority | 仅 pthread + LogManager |
| 后台落盘线程 | 有 | 无（应用层择机 `cfg_check_if_need_save_file`） |
| 首尾 `[system]/dvr=idvr9000` 校验段 | 强校验 | 强校验（加载校验 + 落盘自动补齐固定） |
| 只读保护文件路径 | 编译期宏 `CUSTOM_READONLY_CONFIG_FILE` | 运行时 `cfg_set_read_only_cfg_file` 设置 |
| `cfg_get_value_*` 缺失项 | 自动补项并回写 | 只返回默认值，不回写 |
| 落盘 | 直接覆盖写原文件 | 先写 `.tmp` 再原子 `rename`，掉电安全 |

## 12. 本次检查修复记录

对照 PAR 语义逐项审查，修复/加固以下问题（均已被单元测试覆盖）：

1. **恢复默认数据丢失**：`cfg_resume_def_cfg` 当默认文件为空时会用空内容覆盖并清空现有配置；改为直接返回 `CFG_ERR_EMPTY_FILE`，保持原配置不变。
2. **升级合并误中止**：`cfg_update_cfg` 传入空的 flag 文件时被当作错误返回；改为视作“不覆盖任何项”且正确返回 `CFG_OK`。
3. **写入/回读长度不一致**：`cfg_set_value_*` 未校验长度，可写入超长名/值，落盘后下次无法回读（重启丢配置）；补充长度守卫，超限返回 `CFG_ERR_PARAM`。
4. **原子落盘误报失败**：`rename` 重试计数 off-by-one，极端情况下成功却报 `CFG_ERR_WRITE_FILE`；改为显式成功标记。
5. **跨架构数值判断**：`cfg_get_value_int` 依赖 32 位 `long` 的溢出判断，在 64 位上会静默截断；改为显式按 `int` 范围判定，超范围返回默认值。
6. **只读加载名不符实**：`cfg_load_file_ro` 原本只是“不创建”，加载后仍可写回，与 `_ro` 命名矛盾；改为真只读——只读句柄的 `cfg_save_file*`/`cfg_resume_def_cfg`/`cfg_update_cfg` 返回 `CFG_ERR_READONLY`，保护 `Edvr.default` 等参考文件不被误写（内存改值、另存仍允许）。门面 `param_load_chain` 相应改为 `access` 探测现网后读写加载。
7. **首尾校验段不校验、落盘被破坏**：原实现加载时不校验 `[system]/dvr=idvr9000`、`[end]/dvr=idvr9000` 完整性标记，掉电截断的坏文件被当正常配置使用；且新增段落盘时排在 `[end]` 之后破坏尾标记，导致 `checkConfigFile.sh` 判定文件不完整而回滚配置。现加载强校验首尾校验段（失败返回 `CFG_ERR_INVALID_MARK`，`param_load_chain` 自动回退 `-bak` → `Edvr.default`），落盘时校验段固定在首/尾并自动补齐，校验段保留键禁止改写。
