# 游戏线程任务调度

`FGameThreadExecutorUtility` 是一个纯 C++ 工具类（不是 `UBlueprintFunctionLibrary`，没有蓝图节点），用于把回调同步切到游戏线程执行，或在游戏线程执行前检查某个 `UObject` 弱引用是否仍然有效。它常用于后台网络请求、文件读取、图片解码完成后回到游戏线程更新 `GConfig`、创建纹理或修改 `UObject` 状态。

- 头文件：`Plugins/UnrealProjectDistillPlugin/Source/ProjectDistillPlugins/Public/Utility/FGameThreadExecutorUtility.h`
- 所属模块：`ProjectDistillPlugins`（调用方 `.Build.cs` 需添加该模块）
- 自动化测试：`ProjectDistill.Utilities.GameThreadExecutor`（运行方法见 [日志、调试与自动化测试](LoggingAndTesting.md)）

## 基本执行语义

所有函数的共同规则：

- 当前已在游戏线程调用时：**立即同步内联执行**回调，不等下一帧，也不通过 `AsyncTask` 绕一圈。
- 从工作线程调用非模板投递函数时：通过 `AsyncTask(ENamedThreads::GameThread, ...)` 投递到游戏线程，**调用方立即返回**，不等待回调完成。
- 传入空的 `TFunction` 时直接忽略，不报错也不执行。
- 回调执行时已经位于游戏线程，可以直接调用要求游戏线程的 UE 接口。

## 接口选择

| 接口 | 上下文/参数行为 | 调用线程要求 |
| --- | --- | --- |
| `ExecuteOnGameThread(TFunction<void()>)` | 无上下文检查；捕获的变量生命周期由调用方负责 | 任意线程 |
| `ExecuteOnGameThreadWithContext(TWeakObjectPtr<const UObject>, Callback)` | 在游戏线程真正执行前检查 `Context.IsValid()`；对象已销毁则跳过回调 | 任意线程（但建议弱引用在游戏线程创建） |
| `ExecuteOnGameThreadWithContext(const UObject*, Callback)` | 先把裸指针转成 `TWeakObjectPtr` 再走上面的流程 | **仅游戏线程**；工作线程调用会触发 `ensureMsgf` 并直接返回、不投递 |
| `ExecuteBatchOnGameThread(TArray<TFunction<void()>>)` | 合并为一次投递，按数组顺序依次执行，跳过其中的空回调 | 任意线程（游戏线程调用时整批内联执行） |
| `ExecuteOnGameThreadWithData(TData, Callback)` | 把 `InData` 拷贝或移动进闭包持有，以 `const TData&` 传给回调 | 任意线程 |
| `ExecuteOnGameThreadWithDataAndContext(...)` | 同时提供弱引用上下文检查和数据值持有；`TWeakObjectPtr` 版本可在工作线程调用，`const UObject*` 版本限游戏线程 | 视上下文参数类型而定（同前两行规则） |

> 弱引用检查只保证传入的那个 `UObject` 上下文在执行时存活，不会替你管理 lambda 里捕获的其他裸指针、`UObject*` 成员或栈引用。捕获原始指针字段（例如 `this`）时，应同时让该对象作为 `Context` 传入，确保只有它存活时才解引用。

## 推荐用法

### 1. 后台任务携带结果回到游戏线程

在启动后台线程之前，在游戏线程构造好 `TWeakObjectPtr`。结果用 `ExecuteOnGameThreadWithData` 按值传递，避免后台局部变量在投递后销毁导致悬垂引用：

```cpp
#include "Utility/FGameThreadExecutorUtility.h"
#include "Async/Async.h"

void UMyLoader::FetchConfigAsync()
{
    // 本函数在游戏线程调用；先创建弱引用再进入后台任务
    const TWeakObjectPtr<const UObject> WeakContext(this);

    Async(EAsyncExecution::ThreadPool, [WeakContext]()
    {
        const FString DownloadedText = TEXT("1920"); // 替换为实际后台请求/解析结果

        FGameThreadExecutorUtility::ExecuteOnGameThreadWithDataAndContext(
            WeakContext,
            DownloadedText,
            [](const FString& Value)
            {
                // 游戏线程执行，且 WeakContext 仍存活
                // 注意：回调签名只有 Data；需要访问对象成员时可捕获 this 并以 this 为上下文
            });
    });
}
```

如果回调需要调用对象自身的成员函数，在捕获中带上原始 `this`（或具体子类指针）并同时传入对应的弱引用上下文；只有弱引用有效时 lambda 才会被调用：

```cpp
// 在某个 UObject 派生类的游戏线程方法内：
TWeakObjectPtr<const UObject> WeakContext(this);
Async(EAsyncExecution::ThreadPool, [WeakContext, this]()
{
    const int32 ParsedWidth = 2560;
    FGameThreadExecutorUtility::ExecuteOnGameThreadWithDataAndContext(
        WeakContext,
        ParsedWidth,
        [this](const int32& Width)
        {
            // Context 已在调用前确认有效，这里的 this 仍然存活
            ApplyResolutionWidth(Width);
        });
});
```

### 2. 多个结果按固定顺序落地

后台连续解析出多组配置时，与其分别投递多个回调，不如合并成一批，保证它们在同一次游戏线程投递中按数组顺序执行：

```cpp
TArray<TFunction<void()>> Batch;
Batch.Add([this]() { UConfigUtility::SetDefaultConfigString(TEXT("Video"), TEXT("Quality"), TEXT("High")); });
Batch.Add({}); // 空回调会被跳过
Batch.Add([this]() { UConfigUtility::FlushConfig(UConfigUtility::GetDefaultConfigFileName()); });

FGameThreadExecutorUtility::ExecuteBatchOnGameThread(MoveTemp(Batch));
```

如果这批回调必须在 `this` 销毁后不执行，则逐个用 `ExecuteOnGameThreadWithContext` 投递，或在批次外层包一层弱引用上下文回调（批次内部每个回调默认不做单独的对象有效性检查）。

### 3. 不要把局部引用捕获进延迟回调

从工作线程投递时，lambda 往往在函数返回后才执行。不要捕获后台栈变量的引用：

```cpp
// 错误示例：Value 在后台作用域结束后销毁
// FGameThreadExecutorUtility::ExecuteOnGameThread([&Value]() { Use(Value); });

// 正确做法：按值捕获，或使用 ExecuteOnGameThreadWithData
FString Value = MakeResultOnWorker();
FGameThreadExecutorUtility::ExecuteOnGameThread([Value = MoveTemp(Value)]() mutable
{
    Use(MoveTemp(Value));
});
```

共享可变状态（例如多个异步回调共同递减剩余计数）使用 `TSharedRef` / `TSharedPtr` 配合线程安全引用计数或加锁，参考仓库自带测试 `GameThreadExecutorUtilityTests.cpp` 中 `TSharedRef<FDispatchState, ESPMode::ThreadSafe>` 的写法。

## 线程安全边界速查

| 操作 | 是否必须游戏线程 | 后台调用方式 |
| --- | --- | --- |
| `UConfigUtility` 所有 `Get*` / `TryGet*` / `Set*` / `FlushConfig` | 是（依赖非线程安全的 `GConfig`） | 后台只做网络/文件读取，结果用 Executor 投递回游戏线程再写 ini |
| `UCommonUtility::CreateTextureFromBytes` / `ConvertBytesToTexture2D` | 是（非游戏线程会直接返回 `nullptr` 并写 Error 日志） | 后台只下载/持有压缩字节，投递回游戏线程解码创建纹理 |
| `UZXingUtility::GenerateQRCode` | 是（内部会创建并更新渲染资源，未做线程拦截） | 后台准备好字符串和尺寸，投递回游戏线程生成 |
| `GetBOISInfo` / `GetBaseBoardInfo` | 可在调用线程执行，但会同步走 WMI COM 查询 | 若担心首次 WMI 初始化卡顿，可在工作线程查询字符串，再投递回游戏线程使用结果 |
| `UNetworkUtility::IsValidWebURL` | 纯字符串判断，无 `UObject` / 渲染状态修改 | 任意线程可调用 |

## 验证与排错

在编辑器 **Output Log** 底部命令框运行：

```text
Automation RunTests ProjectDistill.Utilities.GameThreadExecutor
```

测试文件位于 `Source/ProjectDistillPlugins/Private/Tests/GameThreadExecutorUtilityTests.cpp`，编译受 `WITH_DEV_AUTOMATION_TESTS` 保护，测试标记为 `EditorContext | EngineFilter`。它会验证：游戏线程内联执行、空回调忽略、原始上下文模板重载、已销毁弱引用跳过回调、线程池回调切回游戏线程、数据移动后仍存活、批量顺序执行和跳过空项；异步部分最多等待 10 秒。

如果测试超时或失败，先确认编辑器主线程没有被同步阻塞（例如长循环、模态对话框或同步等待游戏线程任务完成的死锁）。不要在工作线程里用阻塞等待去等一个游戏线程回调，尤其当游戏线程本身正在等待该工作线程结束时。
