# 更新日志 (Change Log)

所有主要的更改都将记录在这个文件中。

## [1.0.0.1] - 2026-01-13

### ⚡ 变更 (Changed)
- **Signal Inversion**: 针对 RK3506_20I12O 驱动，自动将硬件 Active Low (NPN) 信号反相为 Active High。
    - 变更前: 无信号=1, 有信号=0
    - 变更后: 无信号=0, 有信号=1 (符合直觉)
- **Pin Mapping**: 移除 SDK 内部的软重映射逻辑，适配最新的 BSP 设备树 (完全 1:1 映射)。

## [1.0.0.0] - 2025-12-12

### ✨ Highlights
FXLocalGPIO SDK 的首个发布版本 (Initial Release)。
为 Feixian Edge Controller (RK3506) 提供高性能的本地 GPIO 访问能力。

### 🚀 新增功能 (Features)

#### C Library (Native)
- **高性能 IO**: 基于 `ioctl` 的直接硬件访问，实现亚毫秒级延迟。
- **Hardware Batch I/O**: 支持 `WriteBatch` 硬件原子操作，实现多路输出（如脉冲+方向）的绝对同步。
- **Input Filtering**: 内置工业级滤波算法，底层直接集成，无需上层软件干预：
    - `SlidingWindow` (滑动窗口模式 - 推荐)
    - `Count` (计数滤波)
    - `TimeThreshold` (时间阈值滤波)
- **Pin Mapping**: 由 BSP 设备树原生支持，SDK 直接 1:1 映射，无额外重排逻辑。
- **Signal Inversion**: 自动将硬件 Active Low (NPN 传感器) 转换为应用层 Active High 语义。

#### C# Wrapper (.NET 8.0)
- **Object-Oriented API**: 提供 `FXLocalGPIOSDKWrapper.dll`，完全面向对象封装 (`IDisposable`, Events)。
- **Event Driven**: 通过 `OnReadDataChanged` 事件实时响应输入变化。
- **Cross-Platform**: 支持动态加载 (`NativeLibrary`)，兼容 Linux-ARM/ARM64/x64。

#### CI/CD & Build
- **GitLab CI**: 集成 `.gitlab-ci.yml`，支持多架构交叉编译 (ARM/ARM64/x64) 并自动打生成版本包。
- **LXC/Docker Ready**: 构建脚本完美适配容器化环境。

### 📃 文档 (Documentation)
- 新增 `README.md`: 包含快速入门、API 说明和故障排查。
- 新增 `FXLocalGPIO_User_Guide.md`: 详细的用户开发指南，包含架构选择和高级滤波配置说明。
