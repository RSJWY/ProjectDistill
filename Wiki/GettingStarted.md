# 快速开始与仓库结构

ProjectDistill 是一个面向 Windows 的 UE 5.9 C++ 宿主工程，主要用于开发和验证 [UnrealProjectDistillPlugin](https://github.com/RSJWY/UnrealProjectDistillPlugin)，同时以子模块挂载 [HotUpdatePlugin](https://github.com/RSJWY/UnrealHotUpdatePlugins)，并内置 Advanced Logging System（ALS）作为日志依赖。项目主模块本身只包含基础模块依赖和 Enhanced Input，默认地图是引擎的 Open World 模板，不包含示例业务玩法。

## 环境要求

| 项目 | 要求 |
| --- | --- |
| 操作系统 | Windows 64 位（工具插件与预编译 ZXing 库声明支持 Win64） |
| 引擎 | Unreal Engine 5.9，以 [ProjectDistill.uproject](../ProjectDistill.uproject) 的 `EngineAssociation` 为准 |
| C++ 工具链 | Visual Studio「使用 C++ 的游戏开发」工作负载、MSVC x64 工具集和 Windows SDK |
| 二维码模块 | `ProjectDistillZXing` 需要 C++20 和异常支持；模块内已开启，无需手动改全局编译选项 |
| ZXing-C++ | v2.3.0 头文件与 Win64 `ZXing.lib` 已随插件子模块附带，无需另装；更换引擎 ABI 时需自行重编替换 |
| 热更插件依赖（可选） | 引擎插件 `ControlFlows`。`HotUpdatePlugin` 在其 `.uplugin` 和 `Build.cs` 中声明依赖它 |

## 拉取代码与初始化子模块

仓库有两个 Git 子模块，地址和跟踪分支见 [.gitmodules](../.gitmodules)：

- `Plugins/HotUpdatePlugin` → `https://github.com/RSJWY/UnrealHotUpdatePlugins.git`（`main`）
- `Plugins/UnrealProjectDistillPlugin` → `https://github.com/RSJWY/UnrealProjectDistillPlugin.git`（`main`）

`Plugins/AdvancedLoggingSystem` 是直接提交进主仓库的普通目录，不是子模块。

```bash
git clone --recursive https://github.com/RSJWY/ProjectDistill.git
cd ProjectDistill
```

已经克隆但未初始化子模块，或子模块目录为空时，执行：

```bash
git submodule update --init --recursive
git submodule status
```

`git submodule status` 每行开头没有 `-` 才表示该子模块已初始化；前缀 `+` 表示子模块工作区当前检出的提交与主仓库记录的指针不同。

## 生成工程并编译

1. 右键 `ProjectDistill.uproject` → **Switch Unreal Engine version**，选择 `5.9`。
2. 右键 `ProjectDistill.uproject` → **Generate Visual Studio project files**。
3. 打开生成的 `ProjectDistill.sln`（或 `.slnx`），选择 **Development Editor**、**Win64**，构建目标 `ProjectDistill`（对应 `ProjectDistillEditor` 编辑器目标）。
4. 打开 `ProjectDistill.uproject`，直接点 **Play** 会进入 [DefaultEngine.ini](../Config/DefaultEngine.ini) 配置的 `/Engine/Maps/Templates/OpenWorld`。要验证游戏内窗口或完整外部配置流程，建议另建测试地图并切换到 Standalone Game 或打包程序运行。

也可以直接用 UBT 批处理脚本构建（PowerShell 示例，先设置本机引擎路径）：

```powershell
$UE = "D:/Unreal/UE_5.9" # 改成本机 UE 5.9 安装目录
& "$UE/Engine/Build/BatchFiles/Build.bat" ProjectDistillEditor Win64 Development `
  -Project="$PWD/ProjectDistill.uproject" -WaitMutex
```

`Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 和 `.sln`/`.slnx` 都在 [.gitignore](../.gitignore) 中忽略。

## 模块、插件名与依赖声明

插件名和 C++ 模块名不相同，写 `.Build.cs` 或蓝图脚本路径时必须用模块名：

| 插件 / 目录 | C++ 模块 | 类型与加载阶段 | 作用 |
| --- | --- | --- | --- |
| 项目主模块 `Source/ProjectDistill` | `ProjectDistill` | Runtime，`Default` | 游戏模块；构建目标为 `ProjectDistill` 和 `ProjectDistillEditor` |
| `UnrealProjectDistillPlugin` | `ProjectDistillPlugins` | Runtime，`PostEngineInit`，Win64 | 配置、文件、窗口、通用、网络工具和游戏线程调度；启动时检查默认配置目录/文件 |
| `UnrealProjectDistillPlugin` | `ProjectDistillZXing` | Runtime，`Default`，Win64 | `UZXingUtility` 二维码生成；隔离 ZXing 所需的 C++20 与异常选项 |
| `AdvancedLoggingSystem` | `ALS` | Runtime，`Default` | 日志运行时、Logs Viewer 和属性检查器 |
| `AdvancedLoggingSystem` | `ALS_Editor` | UncookedOnly，`PostEngineInit` | 编辑器工具栏菜单和编辑器 Logs Viewer |
| `HotUpdatePlugin` | `HotUpdate`、`HotUpdateEditor` | Runtime / Editor | 资源热更新运行时与打包工具；当前宿主尚未配置热更启动流程（见下文） |

在 C++ 模块中调用工具接口时，在调用方的 `*.Build.cs` 里添加模块依赖。注意项目主模块的 [ProjectDistill.Build.cs](../Source/ProjectDistill/ProjectDistill.Build.cs) 默认**没有**声明这两个模块：

```csharp
// ProjectDistillPlugins：配置 / 文件 / 窗口 / 通用 / 网络 / 游戏线程调度
PublicDependencyModuleNames.Add("ProjectDistillPlugins");

// 仅在调用 UZXingUtility 时需要
PrivateDependencyModuleNames.Add("ProjectDistillZXing");
```

`ProjectDistillPlugins` 的公开头文件只直接暴露 UE 引擎类型，工具内部对 `ALS`、`ImageWrapper`、`OpenSSL` 等模块的使用均放在 Private 依赖中。蓝图使用者不需要改 `.Build.cs`，直接在蓝图中搜索 `Get Default Config String`、`Generate QR Code`、`Is Valid Web URL` 等节点即可。

常用头文件引用：

```cpp
#include "Utility/ConfigUtility.h"
#include "Utility/FileUtility.h"
#include "Utility/CommonUtility.h"
#include "Utility/WindowUtility.h"
#include "Utility/NetworkUtility.h"
#include "Utility/FGameThreadExecutorUtility.h"
#include "ZXingUtility.h" // ProjectDistillZXing 模块
```

## 启用插件与目录布局

本仓库 `.uproject` 显式启用了 `ModelingToolsEditorMode`（仅 Editor 目标）、`AdvancedLoggingSystem` 和 `UnrealProjectDistillPlugin`。接入到其他 UE 项目时，至少启用下面前两项；如果要使用本仓库挂载的热更新插件，建议把 `HotUpdatePlugin` 及其依赖 `ControlFlows` 也显式启用：

```json
"Plugins": [
  { "Name": "AdvancedLoggingSystem", "Enabled": true },
  { "Name": "UnrealProjectDistillPlugin", "Enabled": true },
  { "Name": "HotUpdatePlugin", "Enabled": true },
  { "Name": "ControlFlows", "Enabled": true }
]
```

默认目录结构如下。`ProjectDistillPlugins.Build.cs` 通过模块目录向上四级定位 `<宿主项目>/Config/ProjectConfig` 并注册散文件，因此推荐保持 `Plugins/<一级插件目录>/` 的标准布局：

```text
ProjectDistill/
├─ ProjectDistill.uproject
├─ Config/
│  ├─ DefaultGame.ini                    # 含 [Staging] +DisallowedConfigFiles
│  └─ ProjectConfig/ProjectConfig.ini    # 默认外部运行时配置
├─ Source/
│  ├─ ProjectDistill/                    # 游戏主模块
│  ├─ ProjectDistill.Target.cs
│  └─ ProjectDistillEditor.Target.cs
├─ Wiki/                                 # 本文档目录
└─ Plugins/
   ├─ AdvancedLoggingSystem/             # 随主仓库提交的 ALS 源码
   ├─ HotUpdatePlugin/                   # 子模块（含 Content/Maps/Start.umap）
   └─ UnrealProjectDistillPlugin/        # 子模块（含两个 C++ 模块和 ThirdParty/ZXing）
```

不要同时在 `Plugins/` 下保留旧版直接拷贝的 `ProjectDistillPlugins` 模块副本，否则 UBT 会报模块重名。

## 子模块开发与提交顺序

插件子模块日常直接在宿主工程里开发，但 `git submodule update --init` 后子模块通常处于 detached HEAD。准备修改并提交插件代码前，先进入子模块切到分支：

```bash
cd Plugins/UnrealProjectDistillPlugin
git checkout main
# 修改代码、在宿主工程中编译验证后：
git add -A
git commit -m "feat: ..."
git push origin main
```

然后回到宿主工程根目录更新子模块指针并提交：

```bash
cd ../..
git add Plugins/UnrealProjectDistillPlugin
git commit -m "chore: 更新 UnrealProjectDistillPlugin 子模块"
```

只更新本地指针到远端分支最新提交而不改代码时，可执行 `git submodule update --remote Plugins/UnrealProjectDistillPlugin`，检查编译后再提交主仓库指针。`HotUpdatePlugin` 的操作方式相同，目录换成 `Plugins/HotUpdatePlugin`。

## 当前 HotUpdatePlugin 状态与版本差异

`HotUpdatePlugin` 子模块已挂载在 `Plugins/HotUpdatePlugin`，但当前工程仍是普通工具验证工程的配置：

- [DefaultEngine.ini](../Config/DefaultEngine.ini) 的 `GameDefaultMap` 是 `/Engine/Maps/Templates/OpenWorld`，不是 `/HotUpdatePlugin/Maps/Start.Start`。
- [DefaultGame.ini](../Config/DefaultGame.ini) 没有 `[/Script/HotUpdate.HotUpdateSettings]` 配置，`MapsToCook` 也未配置热更地图。
- `.uproject` 未显式列出 `HotUpdatePlugin` 和 `ControlFlows`。若在编辑器中找不到「热更新工具」窗口或构建时报依赖缺失，先确认这两个插件已启用并重新生成工程、编译 `ProjectDistillEditor`。

要在本工程中试验当前子模块版本的热更流程：

1. 启用 `HotUpdatePlugin` 和 `ControlFlows` 后重新编译并打开编辑器。
2. 按本地 [MIGRATION.md](../Plugins/HotUpdatePlugin/MIGRATION.md) 设置启动地图、目标主地图和 `DefaultGame.ini` 的 `[/Script/HotUpdate.HotUpdateSettings]`，并加入 `+MapsToCook`。当前固定提交（`c927b8a`）的设置类 `UHotUpdateSettings` 使用 `Config = Game`，配置项写入 `DefaultGame.ini`，编辑器中也可在 **Project Settings → Plugins → Hot Update Settings** 修改。
3. 编译后可通过主工具栏 Play 按钮旁的「热更新」下拉入口，或 **Tools** 菜单中「热更新」分组下的「热更新工具」菜单项打开打包面板（注册位置见当前 `HotUpdateEditor.cpp`）。

> 上游 GitHub `main` 的 [HotUpdatePlugin Wiki](https://github.com/RSJWY/UnrealHotUpdatePlugins/tree/main/Wiki) 描述的是远端最新代码，可能已改为 `HotUpdate/HotUpdate.ini` 等新配置/目录格式。使用本仓库固定的子模块提交时，以该提交内的 `MIGRATION.md` 和 `Source/HotUpdate/Public/Core/HotUpdateSettings.h` 为准；如果决定采用上游新版 Wiki 的流程，先执行 `git submodule update --remote Plugins/HotUpdatePlugin` 更新子模块并重新编译验证，再提交新的子模块指针。

## 许可证与第三方组件

- `UnrealProjectDistillPlugin` 代码与文档采用 [MITNC-1.0](../Plugins/UnrealProjectDistillPlugin/LICENSE)（源码可用许可证，非 OSI 认证开源协议），再分发前阅读许可证中的版权保留与排除条款。
- 插件内置的 `Source/ThirdParty/ZXing/` 遵循 Apache-2.0，不适用上述 MITNC-1.0。
- `Plugins/AdvancedLoggingSystem` 是第三方插件（[Fab 页面](https://fab.com/s/64efe02d3f99)、[上游文档](https://rterofer.gitbook.io/advanced-logging-system-plugin-documentation)），遵循其自身许可条款。
