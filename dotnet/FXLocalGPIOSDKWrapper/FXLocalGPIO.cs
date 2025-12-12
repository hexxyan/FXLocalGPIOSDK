using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;

namespace FXLocalGPIO.SDK
{
    /// <summary>
    /// 滤波器类型
    /// </summary>
    public enum FilterType
    {
        None = 0,         // 无滤波
        SlidingWindow = 1, // 滑动窗口滤波 (推荐)
        Count = 2,        // 计数滤波
        TimeThreshold = 3 // 时间阈值滤波
    }

    /// <summary>
    /// 边沿类型
    /// </summary>
    public enum EdgeType
    {
        Both = 0,         // 上升沿和下降沿
        Rising = 1,       // 仅上升沿
        Falling = 2       // 仅下降沿
    }

    /// <summary>
    /// 输入滤波器配置
    /// </summary>
    public class InputFilterConfig
    {
        public FilterType Type { get; set; } = FilterType.SlidingWindow;

        // 滑动窗口参数
        public uint WindowSizeMs { get; set; } = 10;
        public uint RisingThreshold { get; set; } = 5;
        public uint FallingThreshold { get; set; } = 5;

        // 计数滤波参数
        public uint CountThreshold { get; set; } = 3;
        public uint TimeWindowMs { get; set; } = 100;

        // 时间阈值参数
        public uint TimeThresholdMs { get; set; } = 10;
        
        // 边沿控制
        public EdgeType EdgeType { get; set; } = EdgeType.Both;
        
        // 静态预设: 强力消抖
        public static InputFilterConfig StrongDebounce => new InputFilterConfig 
        { 
            Type = FilterType.SlidingWindow, 
            WindowSizeMs = 20, 
            RisingThreshold = 15, 
            FallingThreshold = 15,
            EdgeType = EdgeType.Both
        };

        // 静态预设: 快速响应
        public static InputFilterConfig FastResponse => new InputFilterConfig 
        { 
            Type = FilterType.SlidingWindow, 
            WindowSizeMs = 5, 
            RisingThreshold = 3, 
            FallingThreshold = 3,
            EdgeType = EdgeType.Both
        };
    }

    public delegate void OnReadDataChangedDelegate(int index, bool newValue);
    
    /// <summary>
    /// FXLocalGPIO SDK 主类
    /// 提供本地 GPIO 访问能力，支持动态加载和自动资源管理
    /// </summary>
    public class FXLocalGPIOSDK : IDisposable
    {
        private IntPtr _libHandle;
        private bool _isDisposed;
        private bool _isInitialized;
        
        // 原生函数指针
        private NativeMethods.InitDelegate? _init;
        private NativeMethods.DeinitDelegate? _deinit;
        private NativeMethods.SetOutputDelegate? _setOutput;
        private NativeMethods.SetBatchOutputDelegate? _setBatchOutput;
        private NativeMethods.GetInputDelegate? _getInput;
        private NativeMethods.ReadBatchInputDelegate? _readBatchInput;
        private NativeMethods.GetAllDelegate? _getAll;
        private NativeMethods.RegisterCallbackDelegate? _registerCallback;
        
        private NativeMethods.ConfigureFilterDelegate? _configureFilter;
        private NativeMethods.RemoveFilterDelegate? _removeFilter;

        private NativeMethods.StartMonitoringDelegate? _startMonitoring;
        private NativeMethods.StopMonitoringDelegate? _stopMonitoring;

        // 保持回调委托存活，防止被 GC 回收
        private NativeMethods.InputCallbackDelegate? _nativeCallback;

        /// <summary>
        /// 输入数据变化事件
        /// </summary>
        public event Action<int, bool>? OnReadDataChanged;

        /// <summary>
        /// 初始化 FXLocalGPIO SDK
        /// 自动加载库并连接驱动
        /// </summary>
        /// <param name="driverName">驱动名称（如 "RK3506_20I16O"），必填</param>
        public FXLocalGPIOSDK(string driverName)
        {
            if (string.IsNullOrWhiteSpace(driverName))
                throw new ArgumentNullException(nameof(driverName), "必须指定驱动名称（如 'RK3506_20I16O'）");

            LoadLibrary();
            InitializeSDK(driverName);
        }

        /// <summary>
        /// 加载原生库
        /// </summary>
        private void LoadLibrary()
        {
            const string libName = "fxlocalgpio";
            // 平台相关的库文件名
            string fileName = RuntimeInformation.IsOSPlatform(OSPlatform.Linux) ? $"lib{libName}.so" : $"{libName}.dll";
            
            // 搜索路径
            string[] paths = {
                AppContext.BaseDirectory,
                Directory.GetCurrentDirectory(),
                Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location) ?? "",
                "/usr/lib", "/usr/local/lib"
            };

            foreach (var path in paths)
            {
                if (string.IsNullOrEmpty(path)) continue;
                string fullPath = Path.Combine(path, fileName);
                if (File.Exists(fullPath))
                {
                    if (NativeLibrary.TryLoad(fullPath, out _libHandle))
                    {
                        BindFunctions();
                        return;
                    }
                }
            }
            
            // 回退到系统搜索
            if (NativeLibrary.TryLoad(libName, typeof(FXLocalGPIOSDK).Assembly, DllImportSearchPath.SafeDirectories, out _libHandle))
            {
                BindFunctions();
                return;
            }

            throw new DllNotFoundException($"无法加载 {fileName}，已在应用程序目录和系统目录中搜索");
        }

        /// <summary>
        /// 绑定原生函数指针
        /// </summary>
        private void BindFunctions()
        {
            T GetFunc<T>(string name) where T : Delegate
            {
                IntPtr ptr = NativeLibrary.GetExport(_libHandle, name);
                return Marshal.GetDelegateForFunctionPointer<T>(ptr);
            }

            _init = GetFunc<NativeMethods.InitDelegate>("fx_gpio_init");
            _deinit = GetFunc<NativeMethods.DeinitDelegate>("fx_gpio_deinit");
            _setOutput = GetFunc<NativeMethods.SetOutputDelegate>("fx_gpio_set_output");
            _setBatchOutput = GetFunc<NativeMethods.SetBatchOutputDelegate>("fx_gpio_write_batch");
            _getInput = GetFunc<NativeMethods.GetInputDelegate>("fx_gpio_get_input");
            _readBatchInput = GetFunc<NativeMethods.ReadBatchInputDelegate>("fx_gpio_read_batch");
            _getAll = GetFunc<NativeMethods.GetAllDelegate>("fx_gpio_get_all");
            _registerCallback = GetFunc<NativeMethods.RegisterCallbackDelegate>("fx_gpio_register_callback");
            
            _configureFilter = GetFunc<NativeMethods.ConfigureFilterDelegate>("fx_gpio_configure_filter");
            _removeFilter = GetFunc<NativeMethods.RemoveFilterDelegate>("fx_gpio_remove_filter");
            
            _startMonitoring = GetFunc<NativeMethods.StartMonitoringDelegate>("fx_gpio_start_monitoring");
            _stopMonitoring = GetFunc<NativeMethods.StopMonitoringDelegate>("fx_gpio_stop_monitoring");
        }

        /// <summary>
        /// 初始化 SDK 并启动监控
        /// </summary>
        private void InitializeSDK(string driverName)
        {
            if (_init == null) throw new InvalidOperationException("库未正确加载");

            int ret = _init(driverName);
            if (ret != 0)
                throw new Exception($"初始化驱动 '{driverName}' 失败，错误码: {ret}");

            _isInitialized = true;

            // 设置回调
            _nativeCallback = (idx, val, ts) =>
            {
                try { OnReadDataChanged?.Invoke(idx, val != 0); }
                catch { /* 忽略用户回调异常 */ }
            };
            
            _registerCallback!(_nativeCallback);
            
            // 自动启动监控（默认 1ms 轮询）
            _startMonitoring!(1);
        }

        /// <summary>
        /// 写入单个输出
        /// </summary>
        /// <param name="index">输出索引（从 0 开始）</param>
        /// <param name="value">目标值</param>
        public void Write(int index, bool value)
        {
            CheckInit();
            int ret = _setOutput!(index, value ? 1 : 0);
            if (ret < 0) throw new IOException($"Write failed for index {index}. Error code: {ret}");
        }

        /// <summary>
        /// 批量写入输出（硬件原子操作）
        /// </summary>
        /// <param name="mask">位掩码，1 表示要修改该位</param>
        /// <param name="value">目标值</param>
        public void WriteBatch(uint mask, uint value)
        {
            CheckInit();
            int ret = _setBatchOutput!(mask, value);
            if (ret < 0) throw new IOException($"WriteBatch failed. Error code: {ret}");
        }

        /// <summary>
        /// 读取单个输入
        /// </summary>
        /// <param name="index">输入索引（从 0 开始）</param>
        /// <returns>当前值</returns>
        public bool Read(int index)
        {
            CheckInit();
            int ret = _getInput!(index);
            if (ret < 0) throw new IOException($"Read failed for index {index}. Error code: {ret}");
            return ret != 0;
        }

        /// <summary>
        /// 批量读取所有输入
        /// </summary>
        /// <returns>输入位掩码</returns>
        public uint ReadBatch()
        {
            CheckInit();
            int val = _readBatchInput!();
            if (val < 0) throw new IOException("批量读取输入失败");
            return (uint)val;
        }

        /// <summary>
        /// 获取全部 IO 状态
        /// </summary>
        /// <param name="inputs">输入位掩码</param>
        /// <param name="outputs">输出位掩码</param>
        public void GetStatus(out uint inputs, out uint outputs)
        {
            CheckInit();
            _getAll!(out inputs, out outputs);
        }

        /// <summary>
        /// 检查初始化状态
        /// </summary>
        private void CheckInit()
        {
            if (_isDisposed) throw new ObjectDisposedException(nameof(FXLocalGPIOSDK));
            if (!_isInitialized) throw new InvalidOperationException("SDK 未初始化");
        }

        /// <summary>
        /// 配置输入滤波器 (高级对象方式)
        /// </summary>
        /// <param name="pinIndex">引脚索引</param>
        /// <param name="config">滤波器配置对象</param>
        public void ConfigureFilter(int pinIndex, InputFilterConfig config)
        {
            if (config == null) throw new ArgumentNullException(nameof(config));
            CheckInit();

            int ret = _configureFilter!(
                pinIndex, 
                (int)config.Type, 
                config.WindowSizeMs, 
                config.RisingThreshold, 
                config.FallingThreshold,
                config.CountThreshold,
                config.TimeWindowMs,
                config.TimeThresholdMs,
                (int)config.EdgeType
            );

            if (ret != 0)
            {
                throw new IOException($"ConfigureFilter failed with error {ret}");
            }
        }

        /// <summary>
        /// 配置输入滤波器 (原生参数方式 - 兼容滑动窗口)
        /// </summary>
        /// <param name="pinIndex">引脚索引 (0-31)</param>
        /// <param name="type">滤波类型: 0=None, 1=SlidingWindow, 2=Count, 3=TimeThreshold</param>
        /// <param name="windowSizeMs">滑动窗口大小 (毫秒)</param>
        /// <param name="risingThreshold">上升沿阈值 (滑动窗口)</param>
        /// <param name="fallingThreshold">下降沿阈值 (滑动窗口)</param>
        public void ConfigureFilter(int pinIndex, FilterType type, uint windowSizeMs, uint risingThreshold, uint fallingThreshold)
        {
            // 兼容性重载，默认 EdgeType = Both, 其他参数 = 0
            CheckInit();
            int ret = _configureFilter!(
                pinIndex, 
                (int)type, 
                windowSizeMs, 
                risingThreshold, 
                fallingThreshold,
                0, // countThreshold
                0, // timeWindowMs
                0, // timeThreshold
                0  // edgeType = Both
            );

            if (ret != 0)
            {
                throw new IOException($"ConfigureFilter failed with error {ret}");
            }
        }
        
        /// <summary>
        /// 移除输入滤波器
        /// </summary>
        public void RemoveFilter(int pinIndex)
        {
             if (_removeFilter == null) throw new InvalidOperationException("SDK尚未初始化");
             int ret = _removeFilter(pinIndex);
             if (ret != 0) throw new IOException($"移除滤波器失败: Error {ret}");
        }

        public void Dispose()
        {
            if (_isDisposed) return;
            
            if (_isInitialized)
            {
                _stopMonitoring?.Invoke();
                _registerCallback?.Invoke(null!); // 取消注册回调
                _deinit?.Invoke();
            }

            if (_libHandle != IntPtr.Zero)
            {
                NativeLibrary.Free(_libHandle);
                _libHandle = IntPtr.Zero;
            }

            _isDisposed = true;
            GC.SuppressFinalize(this);
        }

        /// <summary>
        /// 析构函数
        /// </summary>
        ~FXLocalGPIOSDK()
        {
            Dispose();
        }
    }
}
