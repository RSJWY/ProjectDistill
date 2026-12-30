# 窗口、通用与网络工具

本页覆盖 `ProjectDistillPlugins` 模块中的 `UWindowUtility`、`UCommonUtility`、`UNetworkUtility` 和 `UFileUtility`。前三个类都是 `UBlueprintFunctionLibrary`（除注明 `BlueprintPure` 外，多数为 `BlueprintCallable`），蓝图可直接按节点名或分类搜索。

二维码和图片转纹理的纹理生命周期要点不同：图片字节转纹理见本文末尾，二维码见 [二维码生成](QRCodeGeneration.md)。

## 先理解 `IsEditorMode()`

`UCommonUtility::IsEditorMode()` 返回 `GEngine != nullptr && GEngine->IsEditor()`。多数窗口函数用它判断是否跳过执行：

- 在编辑器进程内（包括编辑器/PIE 环境）返回 `true`，窗口函数会跳过并写一条 `[WindowUtility] ... is only available in game mode` 的 `Warning` 日志。
- 测试窗口移动、置顶、前置时，优先使用 **Standalone Game（独立进程运行，注意二进制类型）** 或打包后的独立可执行程序验证；不要因为在 PIE 视口内调用没反应就判定接口损坏。
- **例外**：`PopUpWindow` 和当前实现中的 `SimMouseClickEvent` 没有调用 `IsEditorMode()`，具体见下表。

## Windows 窗口操作（`UWindowUtility`）

蓝图分类均为 `WindowUtility`：

| 节点 / 函数 | 参数与行为 | 编辑器模式是否跳过 | 失败或限制时的表现 |
| --- | --- | --- | --- |
| `SetWindowOnTop(StayOnTop)` | 对当前游戏视口原生 HWND 调用 `SetWindowPos`，切换 `HWND_TOPMOST` / `HWND_NOTOPMOST` | 是 | `GameViewport`、SWindow 或 HWND 无效时写 Error 日志 |
| `PopUpWindow(MsgType, Title, Message)` | 弹出系统消息框（底层 `FPlatformMisc::MessageBoxExt(MsgType, Message, Title)`），返回用户点击的 `EAppReturnType` | 否 | 同步弹出并等待用户关闭，不要在高频 Tick 中调用 |
| `SetWindowPosition(Title, X, Y, Width, Height)` | 按窗口标题 `FindWindowW` 查找窗口，移动并缩放到 `(X, Y, Width, Height)`，同时设为 `HWND_TOPMOST` 并同步独立视口尺寸 | 是 | `Title` 为空、`Width/Height <= 0` 或找不到窗口时写 Warning；其他 `SetWindowPos` 失败写 Error |
| `ResizeWindow(WinX, WinY, ResX, ResY)` | 对 `UGameEngine::GameViewportWindow` 调用 `ReshapeWindow` 调整位置和尺寸 | 是 | `GEngine` 不是 `UGameEngine` 或窗口无效时写 Error |
| `BringUEWindowToFront()` | 取 Slate 当前活动顶层窗口，先最小化再还原，配合 `AttachThreadInput` 调用 `SetForegroundWindow` / `BringWindowToTop` 尝试获取前台焦点 | 是 | 受 Windows 前台焦点策略限制，只能尽力激活；找不到窗口时写 Warning |
| `SimMouseClickEvent()` | 在当前系统鼠标光标位置发送一次完整的左键按下 + 抬起（`SendInput`） | **否（代码未做编辑器检查）** | `SendInput` 返回值不等于 2 时写 Error（如目标程序以更高权限运行） |

使用细节：

- `SetWindowPosition` 的 `Title` 是**精确窗口标题**，支持中文（内部调用宽字符 `FindWindowW`）。UE 窗口标题包含项目名和分辨率等信息时，先确认完整标题，或直接用不依赖标题查找的 `ResizeWindow` 调整 UE 主窗口。
- `SetWindowPosition` 每次都会把目标窗口设为置顶（`HWND_TOPMOST`），不只是移动位置。
- `SimMouseClickEvent` 不接受屏幕坐标参数，点击的是**当前光标所在位置**。调用前先把光标移到目标位置（或由玩家自己移过去）；即使在编辑器里调用也会真实发送鼠标事件，触发编辑器界面按钮。它只模拟点击，不负责移动光标或切换窗口焦点。
- 模拟输入、前置窗口等操作受 Windows 完整性级别影响：如果目标窗口以管理员权限运行而游戏不是，系统可能拦截 `SendInput` 或焦点切换。

## 通用、文本与字节转换（`UCommonUtility`）

蓝图主分类为 `CommonUtility`；两个硬件专用节点的分类是 `CommonUtility|Hardware`。

### 环境与文本读取

| 函数 | 行为 | 备注 |
| --- | --- | --- |
| `IsEditorMode()` | 返回 `GEngine->IsEditor()` | 可用于在蓝图/C++ 里自行区分编辑器分支 |
| `ReadText(Path)` | 拼接 `FPaths::SourceConfigDir() + Path` 后用 `FFileHelper::LoadFileToString` 读取物理文件 | 路径相对于项目 `Config/` 目录，例如 `"ProjectConfig/ProjectConfig.ini"` 或 `"MyData.txt"`；失败返回空字符串并写 Warning |

`ReadText` 不走 `GConfig`，也不走 Pak 内虚拟文件读取，而是直接读磁盘文件，因此适用于以散文件放在 `Config/` 下的文本（JSON、TXT、csv 等）。打包时要让自定义文本留在包外，需像 `.ini` 一样配置 NonUFS 暂存/打包排除规则；读取失败和「文件内容本身就是空文件」都会返回空字符串，可通过日志区分。

### UTF-8 与十六进制

| 函数 | 参数与返回值要点 |
| --- | --- |
| `StringToBytesUtf8(String)` | 字符串转 UTF-8 字节数组；空字符串返回空数组（蓝图 DisplayName 为 `As Bytes`） |
| `BytesToStringUtf8(ByteArray, Index = 0, Length = 0x7FFFFFFF)` | 把指定字节片段按 UTF-8 解码。`Length` 默认大值时会自动截到数组末尾；`Index` 越界或 `Length <= 0` 返回空字符串。若从非字符边界截取 UTF-8 多字节字符，可能得到乱码（蓝图 DisplayName 为 `As String`） |
| `BytesToHex(ByteArray, AddSpaces, Index, Length)` | 字节片段转十六进制字符串，`AddSpaces` 控制字节间是否插入空格；调用时显式传齐 `Index` 和 `Length`（整段转换可传 `0` 和 `ByteArray.Num()`） |
| `HexToBytes(Hex)` | 允许包含空格的十六进制字符串转字节数组；输入为空或含非法字符时返回空数组 |
| `HexToInt(Hex)` | 允许空格和可选 `0x` 前缀，返回 `int32`；输入非法或数值超过 `MAX_int32` 时返回 `-1`（因此合法的 `0xFFFFFFFF` 也会因超出有符号范围返回 `-1`，不要把 `-1` 同时当作正常业务值） |

## 只读硬件信息

这些接口只读取本机信息或计算本地摘要，**插件不包含任何授权/许可证校验、到期判断或联网校时逻辑**。

| 函数 | 返回值 | 失败/回退与性能注意 |
| --- | --- | --- |
| `GetMacAddressInfo()` | 形如 `"AA:BB:CC:DD:EE:FF"` 的大写 MAC | 获取失败返回字面提示字符串 `"Failed to get MAC address"`，而不是空字符串；网卡增减、禁用/启用或 VPN 虚拟网卡变化可能影响结果 |
| `GetBOISInfo()` | BIOS 序列号（通过 WMI COM 查询 `Win32_BIOS`） | 沿用旧接口拼写 `BOIS`，蓝图搜索时用 `Get BOIS Info`；失败返回空字符串 |
| `GetBaseBoardInfo()` | 主板序列号（WMI `Win32_BaseBoard`） | 部分品牌机/虚拟机 BIOS 中该字段为空或固定占位值；失败返回空字符串 |
| `GetSystemMachineGuid()` | 注册表 `HKLM\SOFTWARE\Microsoft\Cryptography\MachineGuid` | 读取失败回退 `FPlatformMisc::GetDeviceId()`；再为空回退 `"Unknown_Machine_Guid"`。分类 `CommonUtility\|Hardware` |
| `GetMachineCode()` | 16 位大写十六进制机器特征码 | 由 MachineGuid、核心数+CPU 品牌、C 盘卷序列号和固定盐值拼接后做 SHA-256，取前 16 位 |

调用建议：

- 上述接口都是只读的，不修改系统注册表或硬件状态。
- BIOS 和主板序列号通过 WMI COM 直接查询（不调用新版 Windows 已移除的 `wmic.exe`）。首次初始化 COM/WMI 可能短暂阻塞当前线程，不要每帧调用；需要缓存时在游戏线程初始化后缓存结果，或在工作线程查询后投递回游戏线程。
- `GetMachineCode()` 会受更换 CPU/核心数变化（如超线程/核心配置调整）、更换系统盘或重装系统改变 `MachineGuid`、格式化/更换 C 盘改变卷序列号等因素影响。不要把它当作绝对不可变的硬件锁，更不要在外部未做容错的情况下直接绑定关键功能。它也不是密码学安全凭据。

## HTTP(S) URL 校验（`UNetworkUtility`）

`IsValidWebURL` 是 `BlueprintPure` 节点（分类 `Network Utilities`），只做字符串语法校验，**不发网络请求、不检查域名能否解析或证书是否有效**。

通过条件：

- 以 `http://` 或 `https://` 开头（协议名不区分大小写）。
- 主机支持 ASCII 域名、`localhost`、合法 IPv4（四段且每段 `0-255`）或方括号包裹的合法 IPv6（如 `[::1]`、`[2001:db8::1]`）。纯数字和点的写法必须满足 IPv4 规则。
- 可带端口 `1-65535`；可带路径、查询串和片段，结尾 `/` 不影响结果。
- 域名标签最长 63 字符、主机总长不超过 253 字符，标签不能以 `-` 开头或结尾，只允许 ASCII 字母、数字和 `-`（中文域名需先转 Punycode `xn--...`）。

示例：

| URL | 结果 | 原因 |
| --- | --- | --- |
| `https://example.com/api/prompt?a=1#top` | `true` | 标准 HTTPS 地址 |
| `HTTP://localhost:8188` | `true` | 协议大小写不敏感，允许 localhost 和端口 |
| `http://[::1]:3000/v1` | `true` | 方括号 IPv6 与合法端口 |
| `http://127.0.0.1:65535/` | `true` | 端口上界 65535 合法 |
| `http://example.com` 以外的 `ftp://example.com` | `false` | 仅允许 HTTP/HTTPS |
| `http://user@example.com/` | `false` | Authority 中不允许 `@`（不支持 userinfo 写法） |
| `http://999.1.1.1/` | `false` | 全数字加点被当作 IPv4 严格检查 |
| `http://example.com:0/` 或 `:65536` | `false` | 端口超出 `1-65535` |
| `http://[::1` 或 `http://::1/` | `false` | IPv6 未闭合或缺少方括号 |
| `http://example.com/a b` 或路径中含未编码保留字符 | `false` | 含空白控制字符或未编码的 `< >`、反斜杠、反引号、花括号、竖线等字符；空格请编码为 `%20` |

## 图片字节转纹理（`UCommonUtility`）

两个接口都通过 `ImageWrapper` 自动探测图片格式并解码为 8 位 BGRA，返回 `sRGB = true` 的纹理；解码失败、数据为空、格式无法识别或不在游戏线程调用时返回 `nullptr` 并写 `LogALS` Error：

| 函数 | 返回类型 | 纹理创建方式与采样 |
| --- | --- | --- |
| `CreateTextureFromBytes`（蓝图名 `Create Dynamic From Bytes`） | `UTexture2DDynamic*` | `UTexture2DDynamic::Create` 创建后通过渲染命令写入原始像素数据 |
| `ConvertBytesToTexture2D`（蓝图名 `Convert Bytes To Texture2D`） | `UTexture2D*` | `UTexture2D::CreateTransient`（`PF_B8G8R8A8`）创建，`TF_Bilinear` 过滤，填充像素后 `UpdateResource()` |

使用时注意：

1. **必须在游戏线程调用**。典型后台下载图片流程是：后台下载到 `TArray<uint8>` → 用 `FGameThreadExecutorUtility` 把字节数组按值移动回游戏线程 → 调用上述函数 → 把结果纹理赋给 UMG `Image` 或材质参数。
2. **调用方负责持有引用**。返回的是运行时创建的新纹理对象，没有调用 `AddToRoot()`。请在类成员上用 `UPROPERTY()` 保存它（例如 `UPROPERTY(Transient) TObjectPtr<UTexture2D> DecodedImage;`），或在蓝图里保存到成员变量中，否则对象失去其他强引用后会被垃圾回收。
3. 网络传输或磁盘解码的图片压缩字节可以在工作线程准备好；不要把后台栈上的 `TArray` 引用直接捕获进跨线程回调。
