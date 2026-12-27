# ProjectDistill

ProjectDistill 是一个面向 Windows 的 Unreal Engine 5.9 C++ 工程，用于集成和验证可复用的运行时工具。项目提供配置读写、窗口操作、纹理与二维码生成、游戏线程调度，以及蓝图和 C++ 调试日志。

## 环境要求

- Windows 64 位。
- Unreal Engine 5.9，版本以 [ProjectDistill.uproject](ProjectDistill.uproject) 的 `EngineAssociation` 为准。
- Visual Studio 的「使用 C++ 的游戏开发」工作负载、MSVC x64/x86 工具集和 Windows SDK。
- 仓库已包含 Win64 版 ZXing-C++ 2.3.0 的头文件和静态库。

## 快速开始

```powershell
git clone https://github.com/RSJWY/ProjectDistill.git
cd ProjectDistill
```

1. 右键单击 `ProjectDistill.uproject`，选择 **Generate Visual Studio project files**。如果本机有多个引擎版本，可先用 **Switch Unreal Engine version** 关联 UE 5.9。
2. 打开生成的 `ProjectDistill.sln` 或 `ProjectDistill.slnx`，使用 **Development Editor** 和 **Win64** 构建 `ProjectDistill`。
3. 打开 `ProjectDistill.uproject`。可以创建测试关卡和蓝图，或使用 **Play** 运行当前关卡。工程配置中的默认游戏地图是引擎自带的 Open World 模板。

## 模块与功能

| 模块 | 功能 |
| --- | --- |
| `ProjectDistill` | Unreal 项目主模块，提供 `ProjectDistill` 和 `ProjectDistillEditor` 构建目标。 |
| `ProjectDistillPlugins` | `.ini` 配置读写、Windows 窗口操作、文本与字节转换、硬件信息查询、图片转纹理、HTTP(S) URL 校验和 C++ 游戏线程调度。 |
| `ProjectDistillZXing` | 将文本编码成二维码并输出 `UTexture2D`。蓝图分类为 `ZXing` → `Generation`。 |
| `ALS`、`ALS_Editor` | Advanced Logging System，提供增强日志节点、C++ 调试宏、日志查看器和属性检查器。 |

使用蓝图时，可以直接搜索 `Get Default Config String` 或 `Generate QR Code` 等节点。在 C++ 中调用插件接口时，把对应模块加入调用方的 `.Build.cs`。配置与游戏线程工具使用 `ProjectDistillPlugins`，二维码工具使用 `ProjectDistillZXing`。

[FGameThreadExecutorUtility](Plugins/ProjectDistillPlugins/Source/ProjectDistillPlugins/Public/Utility/FGameThreadExecutorUtility.h) 在游戏线程上直接执行回调，从工作线程调用时则将回调排入游戏线程。它支持按顺序执行一批回调，以及在执行前检查 `UObject` 弱引用是否仍然有效。配置读写和纹理创建应在游戏线程执行。

## 运行时配置

默认配置位于 [Config/ProjectConfig/ProjectConfig.ini](Config/ProjectConfig/ProjectConfig.ini)。插件启动时会在文件缺失时创建默认文件。自定义配置的相对路径从 `Config/ProjectConfig/` 解析，例如 `Video/Settings.ini`。

默认配置以散文件随 Win64 包发布，可在打包后编辑。新增需要随包发布的 `.ini` 文件时，在 [Config/DefaultGame.ini](Config/DefaultGame.ini) 的 `[Staging]` 节中为该文件添加 `+DisallowedConfigFiles` 条目，避免它被当作引擎配置打入 pak。

## 自动化测试

场景切换的交互测试地图为 `Content/Tests/SceneTransition/Transition_A`。普通 **Play（PIE）** 使用视口加载页，**Standalone Game** 使用 MoviePlayer 加载画面。自动化用例 `ProjectDistill.SceneTransition.PIE` 验证编辑器中的实际加载控件，`ProjectDistill.SceneTransition.RoundTrip` 在真实游戏世界执行 A → B → A；运行命令与覆盖范围见 [场景切换测试](Tests/SceneTransition/README.md)。封装位于插件，测试代码、地图和 HUD 位于本项目。

构建并打开编辑器后，在 **Output Log** 的命令输入框执行以下命令，运行游戏线程调度的自动化测试。

```text
Automation RunTests ProjectDistill.Utilities.GameThreadExecutor
```

## 目录与文档

- [Source/](Source/) 包含项目主模块及 Game、Editor 构建目标。
- [Config/](Config/) 包含引擎、输入和项目运行时配置。
- [ProjectDistillPlugins 使用说明](Plugins/ProjectDistillPlugins/README.md) 包含插件依赖和 C++ 调用示例。
- [ConfigUtility API](Plugins/ProjectDistillPlugins/ConfigUtility.md) 说明配置类型、路径解析和批量写入。
- [Advanced Logging System](Plugins/AdvancedLoggingSystem/) 包含运行时模块、编辑器模块和插件资源。
