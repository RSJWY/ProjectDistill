# 运行时配置与散文件打包

`UConfigUtility` 封装 `GConfig`，为蓝图和 C++ 提供同一套 `.ini` 读写接口；`UFileUtility` 提供配置目录路径和手动建文件能力。它的目标是把业务设置放在普通的磁盘 `.ini` 文件中，而不是把外部 ini 打进 `.pak` 后再读取。

完整的函数签名与蓝图分类见 [ConfigUtility.md](../Plugins/UnrealProjectDistillPlugin/ConfigUtility.md)，本文重点说明文件位置、读写语义和打包验证流程。

## 默认目录与启动初始化

默认配置文件名为 `ProjectConfig.ini`，默认目录通过 `UFileUtility::GetConfigPath()` 返回：

| 运行形态 | 默认配置目录 |
| --- | --- |
| 编辑器（`WITH_EDITOR`） | `<项目源码目录>/Config/ProjectConfig/` |
| 非编辑器运行时 | `FPaths::ProjectDir()/Config/ProjectConfig/`（即打包布局中的 `<项目名>/Config/ProjectConfig/`） |

`ProjectDistillPlugins` 模块在 `PostEngineInit` 加载时会执行 `EnsureConfigFile()`：目录不存在则创建目录树，`ProjectConfig.ini` 不存在则创建空文件，并通过 `JustLog` 写入 `LogALS`（Info 或 Error）。

> 本仓库默认配置模板在 [Config/ProjectConfig/ProjectConfig.ini](../Config/ProjectConfig/ProjectConfig.ini)。启动初始化只会创建空文件，不会从引擎的 `DefaultGame.ini` 合并业务键值。

## 路径解析规则

所有 `UConfigUtility` 路径参数都经过 `NormalizeConfigPath()` 处理：

1. 空字符串原样返回空（同时输出 Warning），后续读取返回默认值 / `NotFound`，写入直接放弃并输出 Error。
2. 没有扩展名时自动补 `.ini`。
3. 相对路径拼到 `UFileUtility::GetConfigPath()` 下；绝对路径原样保留。
4. 最后交给 `FConfigCacheIni::NormalizeConfigIniPath()` 规范化分隔符和路径。

| 传入参数 | 解析结果示例 |
| --- | --- |
| `"ProjectConfig.ini"` 或 `"ProjectConfig"` | `<配置目录>/ProjectConfig.ini` |
| `"Video/Settings.ini"` 或 `"Video/Settings"` | `<配置目录>/Video/Settings.ini` |
| `"D:/Configs/Game.ini"` | `D:/Configs/Game.ini` |
| `"ProjectConfig/ProjectConfig.ini"` | `<配置目录>/ProjectConfig/ProjectConfig.ini`（重复嵌套，通常不是预期路径） |

注意：

- 相对路径不要重复带基础目录名 `ProjectConfig/`。
- `UFileUtility::CreateCustomConfigFile()` 会把参数拼到 `GetConfigPath()` 后面，适合传相对文件名；绝对路径场景直接用 `UConfigUtility` 的 `Set*` 即可，它们会自动创建父目录和文件。
- 在 `UConfigUtility` 中，路径、Section、Key 任一为空都会拒绝操作并写 Error 日志。

## 选择读取方式

支持 9 种类型：`String`、`Int`、`Float`、`Bool`、`Vector`、`Rotator`、`Color`、`Array`、`SingleLineArray`。每种类型都有三组命名前缀：

| 前缀 / 类别 | 参数特点 | 找不到文件或键时的行为 | 蓝图分类示例 |
| --- | --- | --- | --- |
| `GetConfig*`（Custom Path） | 传 `ConfigPath`、`Section`、`Key` 和 `Default`（数组除外） | 返回传入的 `Default`；数组返回空数组 | `ConfigUtility\|Get (Custom Path)` |
| `GetDefaultConfig*`（Default Path） | 固定读写 `ProjectConfig.ini`，只传 `Section`、`Key` 和 `Default` | 同上 | `ConfigUtility\|Get (Default Path)` |
| `TryGetConfig*` / `TryGetDefaultConfig*` | 无 `Default`，输出 `OutValue` 和 `EConfigOutcome` | 返回 `NotFound`，不打印「文件不存在」的 Warning | `ConfigUtility\|Check (...)` |

`TryGet*` 在蓝图中通过 `ExpandEnumAsExecs` 展开为 `Found` / `NotFound` 两个执行引脚；在 C++ 中检查 `Outcome == EConfigOutcome::Found` 后再使用 `OutValue`。数组的 `TryGet` 以底层 `GetArray` 返回的元素数 `> 0` 判定 `Found`，因此「键存在但数组为空」也会得到 `NotFound`。

两种数组在磁盘上的格式不同：

```ini
[Video]
; 标准数组（Array）：多行同 Key
Quality=A
Quality=B

; 单行数组（SingleLineArray）：括号逗号分隔
Presets=(Low,Medium,High)
```

写入示例文件后，引擎保存 ini 时会在文件头写入 `;METADATA=(Diff=true, UseCommands=true)` 并重排键值。键和值由 `GConfig` 管理，不要依赖手工注释或原始行顺序保持不变。

## 写入与批量落盘

每次 `SetConfig*` / `SetDefaultConfig*` 在写入前会：

1. 检查父目录和目标文件是否存在，缺失则创建空文件。
2. 检查该文件在 `GConfig` 中的缓存分支是否存在或为 `NoSave`。UE 5.9 懒加载的外部 ini 默认标记 `NoSave`，只 `Set` + `Flush` 不会写盘；插件用 `GConfig->LoadFile()` 建立可保存分支，且已可保存时不重复 `LoadFile`（避免丢掉未落盘的内存修改）。
3. 调用 `GConfig->Set*`，再按全局开关 `bAutoFlush`（默认 `true`）执行 `GConfig->Flush(false, Path)`。

批量修改同一个或多个文件时，关闭自动落盘，最后逐个 `FlushConfig` 并恢复开关：

```cpp
#include "Utility/ConfigUtility.h"

UConfigUtility::SetFlushOnWrite(false);

UConfigUtility::SetConfigInt(TEXT("Video/Settings.ini"), TEXT("Graphics"), TEXT("ResWidth"), 1920);
UConfigUtility::SetConfigInt(TEXT("Video/Settings.ini"), TEXT("Graphics"), TEXT("ResHeight"), 1080);
UConfigUtility::SetDefaultConfigString(TEXT("Player"), TEXT("Name"), TEXT("Alice"));

UConfigUtility::FlushConfig(TEXT("Video/Settings.ini"));
UConfigUtility::FlushConfig(UConfigUtility::GetDefaultConfigFileName());

UConfigUtility::SetFlushOnWrite(true);
```

注意事项：

- `SetFlushOnWrite` 修改的是进程级静态布尔值，不是按文件独立设置，也不是线程安全的；不要在多个线程并发切换它。异常分支或提前 `return` 前也要恢复为 `true`。
- `FlushConfig` 只刷新指定文件；参数传相对路径即可，它内部也会走 `NormalizeConfigPath`。
- `GConfig` 相关读写必须在**游戏线程**调用。后台线程读到结果后，使用 [游戏线程任务调度](GameThreadExecution.md) 回到游戏线程再写配置。

蓝图示例（默认配置文件）：

```text
Get Default Config Int (Section="Graphics", Key="ResWidth", Default=1920)
Set Default Config Int (Section="Graphics", Key="ResWidth", Value=2560)
Try Get Default Config Bool (Section="Graphics", Key="VSync")
  ├─ Found    → 使用 OutValue
  └─ NotFound → 按默认关闭 VSync 处理
```

## 让配置文件以散文件随包发布

只把 `.ini` 放在 `Config/ProjectConfig/` 还不够：Unreal 的 UAT 会默认把项目 `Config/` 下的 ini 当引擎配置打进 `.pak`，包内副本可能遮蔽或覆盖包外散文件。本仓库同时做了两层处理：

1. [ProjectDistillPlugins.Build.cs](../Plugins/UnrealProjectDistillPlugin/Source/ProjectDistillPlugins/ProjectDistillPlugins.Build.cs) 把 `<宿主项目>/Config/ProjectConfig/**` 加入 `RuntimeDependencies`，使这些文件以 NonUFS（散文件）形式复制到 Staging 目录。
2. [Config/DefaultGame.ini](../Config/DefaultGame.ini) 的 `[Staging]` 节通过 `+DisallowedConfigFiles` 禁止 UAT 把对应 ini 打进 pak。

当前工程已配置：

```ini
[Staging]
+DisallowedConfigFiles=ProjectDistill/Config/ProjectConfig/ProjectConfig.ini
```

新增一个随包发布的配置文件（例如 `Config/ProjectConfig/Video/Settings.ini`）时：

1. 在打包前把该文件放进项目的 `Config/ProjectConfig/`。`RuntimeDependencies` 的通配符在构建时展开，运行时才在玩家机器上新建的文件不会出现在这次构建的产物里。
2. 在 `[Staging]` 中添加对应条目，保持前面的项目目录前缀与实际宿主目录名一致（本工程为 `ProjectDistill`）：

   ```ini
   [Staging]
   +DisallowedConfigFiles=ProjectDistill/Config/ProjectConfig/ProjectConfig.ini
   +DisallowedConfigFiles=ProjectDistill/Config/ProjectConfig/Video/Settings.ini
   ```

3. 如果宿主插件没有放在默认的 `Plugins/UnrealProjectDistillPlugin/` 一级位置，`ProjectDistillPlugins.Build.cs` 向上四级推导出的 `Config/ProjectConfig` 路径会失效，需要按实际目录调整 `Build.cs` 中的路径推导或自行添加 `RuntimeDependencies`。
4. 重新打包，并检查 Staging/输出目录：文件应出现在 `<项目名>/Config/ProjectConfig/` 下，且不应被 `.pak` 内的同名引擎配置遮蔽。

## 发布后验证

按下面顺序确认外部修改真的生效：

1. 打出 Windows 包后，找到散文件 `.../ProjectDistill/Config/ProjectConfig/ProjectConfig.ini`（非编辑器运行时 `FPaths::ProjectDir()` 指向 `<项目名>/` 目录）。
2. 关闭游戏进程，用文本编辑器把某个已知键（如 `ResWidth`）改成新值并保存。
3. 启动打包后的游戏（或 `ProjectDistill.exe` 启动器），在游戏线程调用 `GetDefaultConfigInt` 或 `GetConfigInt` 读取，确认拿到修改后的值而不是构建时的缓存值。
4. 在游戏内调用一次 `SetDefaultConfigInt` 并退出（批量模式则先 `FlushConfig`），再打开磁盘上的 ini 确认值已写入；若写入失败，到 `Saved/Logs/` 的 UE 日志中过滤 `LogALS` 查看 `[ConfigUtility]` 错误。

若修改包外 ini 没生效，优先检查：路径是否多拼了 `ProjectConfig/`、文件是否被 UAT 同时打进 pak（漏配 `DisallowedConfigFiles`）、目标机器目录是否有写权限，以及读取代码是否在游戏线程执行。
