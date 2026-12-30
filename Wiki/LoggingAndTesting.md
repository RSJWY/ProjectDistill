# 日志、调试与自动化测试

`UnrealProjectDistillPlugin` 把内部日志统一交给 Advanced Logging System（ALS），通过 `JustLog` 宏输出；`HotUpdatePlugin` 和引擎自身则使用标准 `UE_LOG` 日志分类。排查问题时，先看 UE **Output Log** 或磁盘上的引擎日志文件，再按需打开 ALS 的图形化日志窗口。

## ALS 在本仓库中的位置

| 项目 | 内容 |
| --- | --- |
| 插件目录 | `Plugins/AdvancedLoggingSystem/`（直接随主仓库提交，非子模块） |
| 版本信息 | `AdvancedLoggingSystem.uplugin` 中 `VersionName` 为 `1.7`，`EngineVersion` 为 `5.9.0` |
| 模块 | `ALS`（Runtime，平台含 Win64/Mac/Linux/Android）、`ALS_Editor`（UncookedOnly） |
| 启用位置 | `ProjectDistill.uproject` 显式启用 `AdvancedLoggingSystem`；`UnrealProjectDistillPlugin.uplugin` 也声明依赖它 |
| 上游资料 | [Fab 页面](https://fab.com/s/64efe02d3f99)、[官方文档](https://rterofer.gitbook.io/advanced-logging-system-plugin-documentation) |

其他 UE 工程如果只拷贝 `UnrealProjectDistillPlugin` 而没有安装 ALS，会出现插件依赖未满足或链接不到 `ALS` 模块的错误。把 ALS 放到目标工程的 `Plugins/AdvancedLoggingSystem/` 或引擎 Marketplace 插件目录，并在 `.uproject` 中启用即可。

## 插件内部日志的输出格式

工具插件的 `.cpp` 通过：

```cpp
#include "ALS_Macro.h"

JustLog(ELogSeverity::Info,    TEXT("普通状态信息"));
JustLog(ELogSeverity::Warning, TEXT("参数或环境不满足，已跳过"));
JustLog(ELogSeverity::Error,   FString::Printf(TEXT("写入失败: %s"), *FullPath));
```

输出日志。其行为要点：

- 宏内部固定构造 `EPrintMode::LogOnly` 的 `FPrintConfig`，**不会往屏幕上打印调试字符串**（不要因为屏幕上看不到字就认为日志没写）。
- `Context` 固定为 `nullptr`，不依赖 `World`，因此在模块 `StartupModule`（`PostEngineInit`）阶段创建配置目录/文件时也能安全调用。
- 日志进入 UE Output Log 的 **`LogALS`** 日志分类：Info、Warning、Error 分别映射为 `Display`、`Warning`、`Error` 级别，并带有无上下文标识。
- 在编辑器中打开 **Window → Output Log**（或顶部 **Window → 输出日志**），在过滤下拉框中选择 `LogALS`，或在搜索框输入 `LogALS`、`[ConfigUtility]`、`[WindowUtility]`、`[CommonUtility]`、`GenerateQRCode` 等关键字。
- 引擎自身也会把 `LogALS` 写入项目的 UE 日志文件：编辑器/未打包工程通常在 `Saved/Logs/ProjectDistill.log`，打包程序则位于其运行项目的 `Saved/Logs/` 目录下。启动早期或崩溃前的日志优先查这个文件。

如果你在自己拥有 `UObject` 上下文的游戏类代码中写日志，可以继续使用原生 `UE_LOG(LogTemp, ...)`，也可以使用 ALS 的 `LogInfo` / `LogWarn` / `PrintInfo` 等宏。调用方自定义模块若用这些宏，记得在 `.Build.cs` 中添加 `"ALS"` 依赖。

## 打开 ALS Logs Viewer 与属性检查器

ALS 的图形窗口适合在运行时查看它收集的消息和上下文对象，但启动早期无 `World` 的日志仍应以 Output Log 和 `Saved/Logs/*.log` 为准。

### 编辑器中查看历史日志

主编辑器关卡工具栏 **Play 按钮组旁**有一个 **ALS** 下拉按钮（窗口较窄时可能收进工具栏溢出菜单）。点击后选择：

- **Open Logs Viewer**：打开编辑器 Logs Viewer 窗口。
- **Manage PrintString (ALS)** / **Manage PrintString (Regular)**：批量管理蓝图中的打印节点。

### 游戏 / PIE 运行时打开窗口

| 入口 | 默认操作 | 生效条件与说明 |
| --- | --- | --- |
| 快捷键打开 Logs Viewer | **Ctrl + Shift + L** | `bDisableALSBindings` 默认 `false`（未禁用快捷键），且当前存在游戏世界和 `PlayerController`；由 Slate 全局输入预处理器监听，PIE 运行时前台在编辑器窗口也可能响应 |
| 快捷键打开 Property Inspector | **Ctrl + Shift + P** | 同上；用于查看对象属性日志 |
| 控制台命令 `alslogs` | 在控制台输入 `alslogs` 回车 | 需文件日志功能允许：非 Shipping 下默认 `bEnableFileLog = true`；Shipping 还需额外开启 `bEnableFileLogInShipping` |
| 控制台命令 `alsproperty` | 在控制台输入 `alsproperty` 回车 | 非 Shipping 默认允许；Shipping 需开启 `bEnableInspectorInShipping` |
| 蓝图节点 `Open Logs Viewer` / `Close Logs Viewer` | 分类 `AdvancedLoggingSystem\|LogsViewer` | 需要提供有效的 `PlayerController` 和游戏世界上下文 |

相关设置在编辑器 **Project Settings → Plugins → Advanced Logging System**（配置类 `UALS_Settings`，`Config = Game`，对应 `DefaultGame.ini` 中 `[/Script/ALS.ALS_Settings]` 节；本仓库目前未覆盖默认值，全部使用 C++ 默认值）：

- `bDisableALSBindings`：设为 `true` 可关闭全局快捷键。若你的项目本身占用了 `Ctrl+Shift+L` 或 `Ctrl+Shift+P`，建议开启或改用 `LogToggleChord` / `PropertyToggleChord` 自定义按键。
- `bOverrideInputMode`（默认 `true`）：ALS 窗口打开时会自动把输入模式切到 `GameAndUI` 并显示鼠标光标。如果项目有特殊的鼠标锁定/虚拟光标框架，可关闭该项并自行管理输入模式（例如手动 `Shift+F1` 释放鼠标）。
- `FileLogRootDir`：默认 `Saved/Logs/ALS`。文件日志开启后，ALS 会在这里写入自己的会话日志文件。

## 其他常用日志分类

| 来源 | 日志分类 | 排查内容 |
| --- | --- | --- |
| 工具插件配置/文件/窗口/通用/Zxing 工具 | `LogALS` | 配置路径规范化失败、建文件失败、窗口模式跳过、图片解码失败、二维码生成失败 |
| 热更新运行时 | `LogHotUpdate` | `ManifestUrl` 是否为空或非法、latest.json 请求、下载、校验和补丁挂载（`HotUpdateManager` 等） |
| 热更新编辑器打包 | `LogHotUpdateEditor` | 模块启动、基础包/补丁构建流程（打包细节也可看 UAT 输出日志） |
| UE 自动化测试 | `LogAutomationController`、`LogAutomationTest` | 测试发现、断言失败、超时和最终通过/失败汇总 |

## 运行自动化测试

仓库当前内置的自动化测试是游戏线程调度测试 `ProjectDistill.Utilities.GameThreadExecutor`（`WITH_DEV_AUTOMATION_TESTS` 下编译，标记为 `EditorContext | EngineFilter`）。Development Editor 构建默认包含它。

### 方式一：Output Log 命令

1. 用 **Development Editor / Win64** 编译 `ProjectDistillEditor` 并打开编辑器。
2. 在编辑器底部 **Output Log** 面板的命令输入框（Cmd 输入框，不是搜索过滤框）输入：

   ```text
   Automation RunTests ProjectDistill.Utilities.GameThreadExecutor
   ```

3. 回车执行。测试中的跨线程部分通过 Latent Automation Command 等待回调，最长等待 10 秒。执行完后在 Output Log 搜索 `Automation` 或 `Test Completed`，确认结果为 Passed。

### 方式二：Session Frontend 图形界面

1. 在编辑器中打开 **Session Frontend**（可从编辑器菜单搜索框输入 `Session Frontend` 打开）。
2. 切到 **Automation** 标签页。
3. 在搜索框输入 `ProjectDistill.Utilities.GameThreadExecutor`（或搜索 `ProjectDistill.Utilities`），勾选该测试后点击 **Start Tests**。
4. 运行期间不要在游戏线程执行死循环或长时间同步等待后台线程。测试的 10 秒超时是专门用来捕获「游戏线程没有处理投递任务」这类卡死的。

测试源码在 [GameThreadExecutorUtilityTests.cpp](../Plugins/UnrealProjectDistillPlugin/Source/ProjectDistillPlugins/Private/Tests/GameThreadExecutorUtilityTests.cpp)，新增 `FGameThreadExecutorUtility` 行为时可参照其中的 `IMPLEMENT_SIMPLE_AUTOMATION_TEST` 和 `ADD_LATENT_AUTOMATION_COMMAND` 写法补充用例。

## 常见问题速查

| 现象 | 排查方向 |
| --- | --- |
| 日志窗口和 Output Log 都看不到二维码/配置报错 | 确认搜的是 Output Log 过滤而非蓝图上屏幕打印；检查 `LogALS` 分类和 `Saved/Logs/ProjectDistill.log`；`Get*` 正常走默认值的路径不会输出 Error，文件不存在时 `TryGet*` 也刻意保持静默 |
| 编辑器/PIE 调用窗口函数只出现一条 Warning | 这是预期保护行为（除 `PopUpWindow` 和 `SimMouseClickEvent` 外均跳过编辑器模式）；改用独立程序验证 |
| `SimMouseClickEvent` 在编辑器里误点了编辑器按钮 | 当前代码没有编辑器模式守卫，会在任意环境发送真实鼠标事件；调用方自行加 `!IsEditorMode()` 判断 |
| 后台线程写配置后文件没变或行为异常 | `GConfig` 必须在游戏线程使用；确认用 `FGameThreadExecutorUtility` 切回游戏线程，并在批量写入最后调用 `FlushConfig` 或恢复 `SetFlushOnWrite(true)` |
| 打包后外部 ini 修改无效 | 对照 [运行时配置与散文件打包](RuntimeConfiguration.md) 检查 `RuntimeDependencies` 路径推导和 `DefaultGame.ini` 的 `+DisallowedConfigFiles` |
| 提示找不到模块 `ProjectDistillPlugins` / `ProjectDistillZXing` | 子模块未初始化或目录布局不是 `Plugins/<一级插件目录>/`；重新执行 `git submodule update --init --recursive` 后生成工程文件 |
| UBT 报模块重名 | 检查 `Plugins/` 下是否同时存在拆分前的旧 `ProjectDistillPlugins` 目录和子模块 `UnrealProjectDistillPlugin` 内的同名模块 |
| 热更界面/Wiki 说明对不上 | 本仓库固定的 `HotUpdatePlugin` 子模块提交可能落后于远端 `main`；对照本地 `Plugins/HotUpdatePlugin/MIGRATION.md` 与当前提交源码，或更新子模块后再参考新版上游 Wiki |
