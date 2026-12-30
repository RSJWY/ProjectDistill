# 二维码生成

二维码生成由独立模块 `ProjectDistillZXing` 中的 `UZXingUtility::GenerateQRCode` 提供，底层使用随插件附带的 ZXing-C++ v2.3.0 静态库。输入文本和尺寸后生成一张黑白 `UTexture2D`，可直接用于 UMG 显示或材质贴图。

- 头文件：`#include "ZXingUtility.h"`
- 导出宏：`PROJECTDISTILLZXING_API`（说明它属于 `ProjectDistillZXing` 模块，不属于 `ProjectDistillPlugins`）
- 蓝图分类：`ZXing|Generation`，节点名 `Generate QR Code`
- 模块限制：Win64（`.uplugin` 中 `PlatformAllowList` 只包含 Win64）

## 为什么二维码在单独模块里

ZXing-C++ 需要 **C++20** 和标准异常（`bEnableExceptions = true`）。`ProjectDistillZXing.Build.cs` 只在这个模块内开启这些选项，避免把 C++20 或异常编译设置传染给主模块 `ProjectDistillPlugins` 和所有调用方。

因此：

- C++ 调用方除了模块能包含到的引擎依赖外，必须在 `.Build.cs` 加上：

  ```csharp
  PrivateDependencyModuleNames.Add("ProjectDistillZXing");
  ```

  如果头文件被你自己的公开头文件直接包含，则改为 `PublicDependencyModuleNames`；只在 `.cpp` 中使用时用 `PrivateDependencyModuleNames` 即可。

- 编译/链接报错 `ZXing` 相关符号 unresolved external，通常是漏加 `ProjectDistillZXing` 模块依赖，或 `ZXing.lib` 与当前编译器工具链 ABI 不兼容。后者需要用匹配当前引擎/MSVC 工具链的选项重编 ZXing-C++ v2.3.0，替换 `Source/ThirdParty/ZXing/lib/Win64/ZXing.lib`（同时注意仓库根 `.gitignore` 默认忽略 `*.lib`，插件子仓库对内置库使用了白名单）。

## 参数与返回值

```cpp
static bool GenerateQRCode(
    FString Content,
    int32 Width,
    int32 Height,
    int32 Margin,
    UTexture2D*& OutTexture);
```

| 参数 | 说明 |
| --- | --- |
| `Content` | 要编码的文本，不能为空。内部通过 `TCHAR_TO_UTF8` 转为 UTF-8，并设置 ZXing `CharacterSet::UTF8`，支持中文等多字节文本 |
| `Width` / `Height` | 期望输出的像素宽高，必须 `> 0`。最终纹理尺寸取 ZXing 实际生成的矩阵 `Matrix.width()` / `Matrix.height()`，以返回纹理的宽高为准 |
| `Margin` | 传给 ZXing `Writer.setMargin(Margin)` 的静区（Quiet Zone）参数；`0` 表示不留额外白边，通常保留默认/适度静区更容易被扫码设备识别 |
| `OutTexture` | 输出纹理引用。函数入口先把 `OutTexture` 置为 `nullptr`；成功时写入新创建的纹理 |
| 返回值 | 参数合法且编码、纹理创建均成功返回 `true`；否则返回 `false` |

实现细节：

- 像素格式为 `PF_B8G8R8A8`，矩阵中为真的格子写 `FColor::Black`，其余写 `FColor::White`（黑码白底）。
- 纹理过滤设置为 `TF_Nearest`（关闭线性插值，避免二维码边缘模糊），`SRGB = true`。
- ZXing 编码阶段的 `std::exception` 会被捕获，返回 `false` 并写一条 `ZXing Generation Error: <原因>` 的 Error 日志。内容过长、超出指定尺寸能容纳的二维码容量等编码失败会走这条路径。

## 蓝图用法

1. 在蓝图图表右键搜索 **Generate QR Code**（分类 `ZXing|Generation`）。
2. 设置 `Content`（例如文本或 URL）、`Width = 512`、`Height = 512`、`Margin = 4`。
3. 从 `OutTexture` 输出引脚连到 UMG `Image` 控件的设置 Brush 节点（例如 `Set Brush from Texture`，或在蓝图成员变量中先保存纹理再绑定到 Image）。
4. 把该 `OutTexture` 存到蓝图成员变量中，不要只把局部返回值直接给临时控件后就不再保留引用；同时可以把控件的图像尺寸设为 `(Width, Height)` 或正方形，避免拉伸变形导致扫码困难。

## C++ 用法与生命周期

生成纹理是 `UTexture2D::CreateTransient` 创建的 Transient 对象，**没有加入 `AddToRoot()`，也没有由静态缓存持有**。调用方必须通过 `UPROPERTY` 成员或 UMG/材质对象引用持有它：

```cpp
#include "ZXingUtility.h"
#include "Components/Image.h"

// 在 UMyWidget（或持有 Image 的 UObject）头文件中声明：
// UPROPERTY(Transient)
// TObjectPtr<UTexture2D> CurrentQRCode;

bool UMyWidget::ShowQRCode(const FString& Payload)
{
    CurrentQRCode = nullptr;
    UTexture2D* NewTexture = nullptr;
    if (!UZXingUtility::GenerateQRCode(Payload, 512, 512, 4, NewTexture))
    {
        return false;
    }

    // 用 UPROPERTY 成员接住返回值，防止后续 GC 回收
    CurrentQRCode = NewTexture;
    if (QRImage) // QRImage 为 UPROPERTY() 持有的 UImage* 成员
    {
        QRImage->SetBrushFromTexture(CurrentQRCode, true);
    }
    return true;
}
```

频繁刷新二维码（例如支付码、配对码轮询）时，旧纹理如果不再被任何 `UPROPERTY` 或 UI 引用，会由 GC 回收。如果希望手动复用纹理而不是每次新建对象，当前接口不提供原地重绘重载，需要自己扩展模块；不要在游戏逻辑里缓存裸指针而不加 `UPROPERTY`。

## 线程要求与常见失败排查

必须在**游戏线程**调用 `GenerateQRCode`：它会执行 `CreateTransient`、锁定像素内存并调用 `UpdateResource()`。当前实现不像 `CreateTextureFromBytes` 那样显式检查 `IsInGameThread()` 并返回错误，而是从引擎资源接口层面要求游戏线程，所以请勿依赖它自动拦截工作线程误调用。后台网络请求拿到文本后，先通过 [FGameThreadExecutorUtility](GameThreadExecution.md) 回到游戏线程再生成。

| 现象 | 优先检查项 |
| --- | --- |
| 立即返回 `false`，日志 `GenerateQRCode: invalid content or size` | `Content` 是否为空、`Width` 或 `Height` 是否 `<= 0` |
| 返回 `false`，日志 `ZXing Generation Error: ...` | 内容是否超过二维码在指定宽高/纠错容量下的上限；尝试减小内容长度或增大尺寸 |
| 纹理指针有效但扫码失败 | 静区 `Margin` 是否太小；UMG 中是否被非等比拉伸或缩放得过小；背景是否透明或叠在不干净背景上 |
| 二维码边缘发虚 | 接口本身已设 `TF_Nearest`；检查外部材质采样器是否强制双线性，或 UI 是否以非整数倍率缩放 |
| 用过一段时间后纹理变空/显示丢失 | 是否只保存在局部变量或普通裸指针成员中，没有 `UPROPERTY` / 蓝图变量引用 |
| 打包后二维码模块缺失 | 目标是否为 Win64，调用模块 `.Build.cs` 是否链接 `ProjectDistillZXing`，以及是否误在仅启用主模块的裁剪目标中遗漏模块引用 |
