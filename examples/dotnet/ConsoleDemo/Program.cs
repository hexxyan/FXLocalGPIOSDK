using System;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using FXLocalGPIO.SDK;

namespace FXLocalGPIODemo
{
    public class FXLocalController : IDisposable
    {
        private FXLocalGPIOSDK _gpio;
        private bool _isMonitoring = false;
        
        // Output State Tracking


        public FXLocalController()
        {
            // SDK 默认 1ms 轮询，传入具体模块型号
            _gpio = new FXLocalGPIOSDK("RK3506_20I12O");
        }

        public bool Initialize()
        {
            try
            {
                Console.WriteLine("✓ SDK已初始化 (默认 Polling: 1ms)");

                // 注册事件回调
                RegisterEventCallbacks();

                _isMonitoring = true;
                return true;
            }
            catch (Exception ex)
            {
                Console.WriteLine($"❌ 初始化失败: {ex.Message}");
                return false;
            }
        }

        private void RegisterEventCallbacks()
        {
            Console.WriteLine("=== 注册事件回调 ===");
            _gpio.OnReadDataChanged += OnReadDataChanged;
            Console.WriteLine("✓ 输入数据变化事件已注册");
        }

        private void OnReadDataChanged(int index, bool newValue)
        {
            if (!_isMonitoring) return;

            string timestamp = DateTime.Now.ToString("HH:mm:ss.fff");
            Console.WriteLine($"[{timestamp}] 📥 输入口 {index} 变化: {(newValue ? "HIGH (1)" : "LOW (0)")}");
            
            // 简单的逻辑演示
            if (index == 0 && newValue)
            {
                Console.WriteLine("   ➤ 检测到 Input 0 上升沿 - 触发动作");
            }
        }

        public async Task RunEventDrivenControl(CancellationToken cancellationToken)
        {
            try
            {
                Console.WriteLine("🚀 开始事件驱动IO控制...");
                
                // 演示初始输出
                ToggleOutput(0);

                Console.WriteLine("📡 系统监听中... (按 '0'-'9' 翻转 OUT0-9, 'a'->10, 'b'->11, 'f'->Input0滤波, 'q' 退出)");

                while (!cancellationToken.IsCancellationRequested)
                {
                    // 非阻塞按键检测
                    if (Console.KeyAvailable)
                    {
                        var key = Console.ReadKey(true).KeyChar;
                        int targetIndex = -1;

                        if (key >= '0' && key <= '9') targetIndex = key - '0';
                        else if (key == 'a' || key == 'A') targetIndex = 10;
                        else if (key == 'b' || key == 'B') targetIndex = 11;
                        else if (key == 'f' || key == 'F') 
                        {
                            ToggleFilter();
                        }
                        else if (key == 'q' || key == 'Q')
                        {
                            Console.WriteLine("停止命令已接收...");
                            break;
                        }

                        if (targetIndex >= 0)
                        {
                            ToggleOutput(targetIndex);
                        }
                    }

                    // 降低 CPU 占用
                    await Task.Delay(50, cancellationToken);
                }
            }
            catch (OperationCanceledException)
            {
                Console.WriteLine("🛑 控制序列被用户取消");
            }
            finally
            {
                // 清理
                _isMonitoring = false;
                Console.WriteLine("✅ 控制序列结束");
            }
        }

        // Output State Array (Assuming max 12 outputs for this driver)
        private bool[] _outputStates = new bool[12];
        private bool _isFilterEnabled = false;

        private void ToggleFilter()
        {
            try
            {
                if (!_isFilterEnabled)
                {
                    Console.WriteLine("🌊 [Filter] 正在为 Input 0 启用滑动窗口滤波 (Window=20ms, Thres=15)...");
                    
                    // 使用新的配置对象方式 - 更清晰
                    var config = new InputFilterConfig
                    {
                        Type = FilterType.SlidingWindow,
                        WindowSizeMs = 20,
                        RisingThreshold = 15,
                        FallingThreshold = 15
                    };
                    
                    _gpio.ConfigureFilter(0, config);
                    
                    _isFilterEnabled = true;
                    Console.WriteLine("✅ [Filter] Input 0 滤波已开启 (Strong Debounce).");
                }
                else
                {
                    Console.WriteLine("🌊 [Filter] 正在移除 Input 0 滤波...");
                    _gpio.RemoveFilter(0);
                    _isFilterEnabled = false;
                    Console.WriteLine("✅ [Filter] Input 0 滤波已关闭 (直通模式).");
                }
            }
            catch (Exception ex)
            {
                Console.WriteLine($"❌ [Filter] 操作失败: {ex.Message}");
            }
        }

        private void ToggleOutput(int index)
        {
            if (index < 0 || index >= _outputStates.Length) return;
            
            _outputStates[index] = !_outputStates[index];
            try 
            {
                _gpio.Write(index, _outputStates[index]);
                Console.WriteLine($"[Output] OUT{index} -> {(_outputStates[index] ? "HIGH" : "LOW")}");
            }
            catch (Exception ex)
            {
                Console.WriteLine($"[Error] write OUT{index} failed: {ex.Message}");
            }
        }

        public void Dispose()
        {
            _gpio?.Dispose();
            Console.WriteLine("✓ 资源已释放");
        }
    }

    class Program
    {
        static async Task Main(string[] args)
        {
            Console.WriteLine("FXLocalGPIO Advanced Demo");
            
            using var cts = new CancellationTokenSource();
            
            // 处理 Ctrl+C
            Console.CancelKeyPress += (s, e) =>
            {
                Console.WriteLine("\n正在停止...");
                e.Cancel = true;
                cts.Cancel();
            };

            using var controller = new FXLocalController();
            
            if (controller.Initialize())
            {
                await controller.RunEventDrivenControl(cts.Token);
            }
        }
    }
}
