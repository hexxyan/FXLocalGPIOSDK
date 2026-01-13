# FXLocalGPIO SDK C# 开发者指南

**版本**: 1.0.0.0
**适用场景**: 飞仙边缘控制器本地 GPIO 开发

本指南专为使用 C# 进行边缘控制器开发的工程师编写，帮助您快速上手 `FXLocalGPIO` SDK。

---

## 1. 核心概念

`FXLocalGPIO` 是一个轻量级、高性能的本地 GPIO 访问库。与 `FXEtherCATSDK` 类似，它采用了现代化的 .NET 设计模式：

*   **IDisposable**: 使用 `using` 语法自动管理资源，无需担心句柄泄露。
*   **事件驱动**: 通过 `OnReadDataChanged` 事件接收输入变化，无需自行编写轮询循环。
*   **Fail Fast**: 遇到底层错误直接抛出异常，而不是返回错误码，确保问题第一时间被发现。

> **📁 快速验证**  
> SDK 包中自带可运行的示例程序，位于 `examples/` 目录下：
> - **C# 示例**: `examples/dotnet/Program.cs` — 交互式控制台演示，支持按键控制输出和滤波开关
> - **C 示例**: `examples/c/test_main.c` — 基础 C 语言调用示例
>
> 可直接编译运行用于快速验证硬件连接。

## 2. 快速开始

### 2.1 添加依赖

SDK 分为两部分：
1.  **C# Wrapper (`FXLocalGPIOSDKWrapper.dll`)**: 纯 .NET 托管程序集，**推荐使用 `anycpu` 版本**，可在所有架构上运行。
2.  **C Native Lib (`libfxlocalgpio.so`)**: 底层实现，已集成在 WebUI 中，无需手动部署。

> **💡 为什么推荐 AnyCPU？**  
> Wrapper DLL 是纯 IL 中间语言，不包含任何原生机器码。它会在运行时由 .NET JIT 编译为目标架构。使用 AnyCPU 版本可简化部署，一个 DLL 适用于所有平台。

请根据目标硬件选择对应的架构文件（仅供参考，实际部署时只需引用 `anycpu` 版本即可）：

| 硬件平台 | 架构目录 | 典型型号 |
| :--- | :--- | :--- |
| **RK3506** | `linux-arm` (armhf) | 20I12O 核心板 |
| T507/RK3576 | `linux-arm64` | 64位 ARM 平台 |
| x64 PC | `linux-x64` | (仅限模拟/调试) |

**部署方式**:
通常情况下 **无需手动拷贝** `libfxlocalgpio.so`，该库已集成在系统组件 `FXEthercatWebUI` 中，会自动注入到系统路径。

> **注意**: 如果遇到 "DllNotFoundException" 或无法加载驱动，请联系系统组获取最新的 `FXEthercatWebUI` 版本。应用程序只需引用 Wrapper DLL 即可。

### 2.2 初始化

必须在构造函数中指定具体的硬件驱动名称：
- `RK3506_20I12O`:  **推荐**，适用于新 BSP (设备树已修复映射)。
- `RK3506_20I12O_REMAP`: **旧兼容**，适用于旧 BSP (需 SDK 软件重排)。

```csharp
using FXLocalGPIO.SDK;

try 
{
    // 初始化 SDK (必须传入硬件型号)
    using var gpio = new FXLocalGPIO("RK3506_20I12O");
    
    Console.WriteLine("GPIO 初始化成功！");
    
    // ... 具体的业务逻辑 ...
    
} // 离开作用域时自动释放资源 (Dispose)
catch (Exception ex)
{
    Console.WriteLine($"初始化失败: {ex.Message}");
}
```

### 2.3 引脚映射与信号反相 (Pin Mapping & Signal Inversion)

**BSP 设备树已原生支持顺序映射**。外壳丝印顺序 (`I00` ~ `I19`) 与底层逻辑索引一致。

| 外壳丝印 (Silk Screen) | SDK 索引 (API Index) |
| :--- | :--- |
| **I00 - I19** | `0 - 19` (直接一一对应) |

> **❗ 信号反相说明**  
> 硬件采用 NPN 传感器 + 上拉电阻设计（Active Low）：
> - 无信号时 GPIO 被拉高 (`1`)
> - 有信号时 GPIO 被拉低 (`0`)
>
> **SDK 已自动反相**，应用层读取时：
> - `Read(pin) == true` → **有信号输入**
> - `Read(pin) == false` → **无信号**

无需关心电气特性，直接使用即可。

## 3. API 详解

### 3.1 单点读写

最基础的操作，直接通过索引访问。

*   **`void Write(int index, bool value)`**: 设置输出。
*   **`bool Read(int index)`**: 读取输入。

```csharp
// 典型场景：点亮一个指示灯
gpio.Write(0, true);  // Out 0 -> High

// 典型场景：读取按钮状态
if (gpio.Read(0))     // In 0 == High ?
{
    Console.WriteLine("按钮被按下");
}
```

### 3.2 批量读写 (Batch I/O)

当需要**同时**操作多个引脚，或追求最高效率时使用。

*   **`void WriteBatch(uint mask, uint value)`**: 硬件原子操作，同一时刻改变多个引脚。
*   **`uint ReadBatch()`**: 一次系统调用读取所有输入状态。

> **何时使用 WriteBatch？**
> 当您控制步进电机驱动器时，`DIR` (方向) 和 `ENA` (使能) 信号往往需要同步切换。如果分两次 `Write`，中间会有微秒级的时间差，可能导致电机误动作。使用 `WriteBatch` 可以完美解决此问题。

```csharp
// 示例：同时设置 Out 0 和 Out 2 为高，Out 1 为低
// mask  = 0x07 (二进制 0000...0111) -> 涉及 bit 0, 1, 2
// value = 0x05 (二进制 0000...0101) -> bit 0=1, bit 1=0, bit 2=1
gpio.WriteBatch(0x07, 0x05);
```

### 3.3 事件监控

SDK 内置了一个高性能轮询线程（默认 1ms 周期），当输入发生变化时触发事件。

```csharp
// 注册事件处理
gpio.OnReadDataChanged += (index, newValue) => 
{
    Console.WriteLine($"[时间戳] 输入 {index} 变更为: {newValue}");
    
    // 可以在这里触发业务逻辑
    if (index == 0 && newValue == true)
    {
        StartMachine();
    }
};
```

### 3.4 输入滤波 (Input Filter)

针对工业现场的电气噪声，SDK 内置了软件滤波算法，支持 `滑动窗口 (Sliding Window)`、`计数 (Count)` 和 `时间阈值 (Time Threshold)` 三种模式。

**推荐使用：滑动窗口模式**

```csharp
// 方式 A: 使用配置对象 (推荐，代码更清晰)
var config = new InputFilterConfig 
{
    Type = FilterType.SlidingWindow,
    WindowSizeMs = 10,
    RisingThreshold = 5,
    FallingThreshold = 5
};
gpio.ConfigureFilter(0, config);

// 方式 B: 使用预设配置
gpio.ConfigureFilter(0, InputFilterConfig.StrongDebounce);

// 移除滤波
gpio.RemoveFilter(0);
```

> **提示**: 滤波是在 SDK 的底层 C 线程中实时处理的，不会阻塞 C# 主线程。过滤后的干净信号会通过 `OnReadDataChanged` 事件上报。

---

## 4. 错误处理哲学

与 EtherCAT SDK 不同，`FXLocalGPIO` **不通过返回值报告错误**。

*   **EtherCAT**: `int ret = ReadSlave(...);` (网络不稳定，失败是常态，需要判断 ret)
*   **LocalGPIO**: `bool val = Read(0);` (本地硬件极稳定，失败异常)

**处理策略**：
如果底层驱动返回错误（如设备未打开、参数越界），SDK 会直接抛出 `IOException` 或 `ArgumentException`。您应该在顶层逻辑中捕获这些异常，而不是在每一行 `Read/Write` 后检查错误码。

```csharp
try 
{
    gpio.Write(0, true);
}
catch (IOException ex)
{
    // 只有在硬件发生严重故障时才会走到这里
    // 此时通常建议报错停机
    Logger.Error("GPIO 硬件故障", ex);
    EmergencyStop();
}
```

---

## 5. 常见问题 (FAQ)

**Q: 为什么不需要 Open() 和 Close() 方法？**
A: 构造函数即 Open，Dispose 即 Close。这是 C# 的标准惯例，能有效防止忘记关闭资源导致的句柄泄露。

**Q: WriteBatch 是线程安全的吗？**
A: 是的。底层使用内核 `ioctl`，保证了操作的原子性。

**Q: 支持哪些硬件型号？**
A: 支持 `RK3506_20I12O` (新BSP) 和 `RK3506_20I12O_REMAP` (旧BSP)。如需适配其他飞仙自研板卡，请联系底层 系统组。
