# 场景切换测试

插件仅提供通用封装。测试 GameMode、HUD、地图生成脚本和自动化测试均位于项目目录。

## 手动体验

打开 `Content/Tests/SceneTransition/Transition_A`，使用普通 **Play（PIE）** 或 **Standalone Game**。

- **Open the other map**：A/B 往返，显示背景、提示和加载动画。
- **Try missing map**：保持当前地图，显示失败原因；之后仍可正常切图。
- **Send duplicate requests**：第一次请求生效，第二次被拒绝；Output Log 输出 `duplicate rejected: YES`。

`Project Settings → Plugins → Scene Loading` 可修改背景、底色、文字颜色、字号、加载文字、随机提示及最短显示时间。默认最短显示 1.5 秒，便于观察小地图的加载画面。背景图需在打包 Cook 规则中包含（例如 Additional Asset Directories to Cook）；仅写在配置文件里的软路径不保证资源自动被烘焙。

PIE 使用各自游戏视口中的 Slate 加载页，先绘制再发起切图，按最短显示时间关闭。实际 OpenLevel 阻塞编辑器线程时，PIE 动画可能短暂停顿；Standalone/发布包使用 MoviePlayer。此封装只支持本地非联机 OpenLevel；不接管 ServerTravel 或其他系统直接发起的 Travel。请勿与其他 MoviePlayer 加载插件同时管理同一次切图。

## 自动化用例

编辑器用例：`ProjectDistill.SceneTransition.PIE`。自动打开测试地图并启动 PIE，检查真实编辑器窗口 Slate 树中加载页的出现、跨地图保持和移除，以及最短显示时间、重复请求和无效请求。可以在 Session Frontend 的 Automation 中运行，或将以下命令中的 `-game` 去掉，并改为运行此用例（报告路径单独设置为 `Saved/SceneTransitionPIEReport`）。

用例：`ProjectDistill.SceneTransition.RoundTrip`。

启动真实游戏世界，验证空引用、缺失地图拒绝且状态恢复、有效请求接受、重复请求不取消当前跳转、A → B → A 实际地图变化、GameInstance/Subsystem 跨地图保留，以及两次 MoviePlayer 画面的开始、结束和最短显示时长。该用例需要渲染环境，不使用 `-nullrhi`。

在项目根目录运行：

```powershell
& 'E:\Unreal\Editor\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  "$PWD\ProjectDistill.uproject" /Game/Tests/SceneTransition/Transition_A `
  -game -windowed -ResX=1280 -ResY=720 -unattended -nosound `
  '-ExecCmds=Automation RunTests ProjectDistill.SceneTransition.RoundTrip' `
  '-TestExit=Automation Test Queue Empty' '-ReportExportPath=Saved/SceneTransitionReport' `
  '-abslog=E:\Unreal\ProjectDistill\Saved\Logs\SceneTransitionTest.log'
```

报告见 `Saved/SceneTransitionReport`，日志见 `Saved/Logs/SceneTransitionTest.log`。本用例在真实地图间跳转，不支持直接在无游戏世界的编辑器会话中运行。

## 重建测试地图

地图已随项目保存。如需从源码重建，先编译 `ProjectDistillEditor`，再执行（脚本保留已存在地图，不覆盖手工修改）：

```powershell
& 'E:\Unreal\Editor\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  "$PWD\ProjectDistill.uproject" -run=pythonscript `
  '-script=E:\Unreal\ProjectDistill\Tests\SceneTransition\CreateTestMaps.py' `
  '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' -unattended -nullrhi -nosound
```

两张地图已加入项目的 `MapsToCook`，不改变项目默认启动地图。
