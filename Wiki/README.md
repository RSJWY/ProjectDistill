# ProjectDistill Wiki

- [快速开始与仓库结构](GettingStarted.md) · 准备 UE 5.9 环境、拉取子模块、编译运行宿主工程，以及区分插件名与 C++ 模块名。
- [运行时配置与散文件打包](RuntimeConfiguration.md) · 读写 `ProjectConfig.ini` 和自定义 `.ini`、批量落盘，并让配置以散文件随包发布且可在包外修改。
- [游戏线程任务调度](GameThreadExecution.md) · 在游戏线程立即执行或从工作线程投递回调，使用弱引用上下文、数据拷贝和批量顺序执行。
- [窗口、通用与网络工具](WindowAndCommonUtilities.md) · 使用 Windows 窗口控制、UTF-8/十六进制转换、只读硬件信息、图片转纹理和 HTTP(S) URL 校验。
- [二维码生成](QRCodeGeneration.md) · 调用 ZXing 模块生成二维码纹理，处理参数校验、纹理生命周期和跨模块编译设置。
- [日志、调试与自动化测试](LoggingAndTesting.md) · 通过 `LogALS` 定位插件日志、打开 ALS 日志窗口、运行游戏线程测试并排查常见问题。
- [UnrealProjectDistillPlugin 使用说明](../Plugins/UnrealProjectDistillPlugin/README.md) · 工具插件的完整功能表、依赖、集成方式、C++ 示例和许可证说明。
- [ConfigUtility API](../Plugins/UnrealProjectDistillPlugin/ConfigUtility.md) · 配置类型、蓝图节点分类、路径解析和写入行为明细。
- [热更新插件迁移指南](../Plugins/HotUpdatePlugin/MIGRATION.md) · 当前子模块固定版本的启动地图、`HotUpdateSettings` 与启动流程接入步骤。
- [HotUpdatePlugin 上游 Wiki](https://github.com/RSJWY/UnrealHotUpdatePlugins/tree/main/Wiki) · 远端 `main` 分支的首包/补丁发布与版本管理流程；使用时注意与本仓库固定的子模块提交是否一致。
