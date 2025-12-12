using FXLocalGPIO.SDK;

/// <summary>
/// 自动输出循环测试程序
/// 每 500ms 切换一个输出，循环遍历所有 12 个输出口
/// </summary>
class AutoOutputDemo
{
    private const int OUTPUT_COUNT = 12;
    private const int TOGGLE_INTERVAL_MS = 500;

    static async Task Main(string[] args)
    {
        Console.WriteLine("=== FXLocalGPIO 自动输出循环测试 ===");
        Console.WriteLine($"输出数量: {OUTPUT_COUNT}, 切换间隔: {TOGGLE_INTERVAL_MS}ms");
        Console.WriteLine("按 Ctrl+C 退出\n");

        try
        {
            using var gpio = new FXLocalGPIOSDK("RK3506_20I12O");
            Console.WriteLine("✅ GPIO 初始化成功\n");

            // 注册输入变化事件
            gpio.OnReadDataChanged += (index, val) =>
            {
                Console.WriteLine($"[INPUT] I{index:D2} -> {(val ? "HIGH" : "LOW")}");
            };

            int currentOutput = 0;
            bool currentState = false;

            // 无限循环
            while (true)
            {
                // 切换当前输出状态
                currentState = !currentState;
                gpio.Write(currentOutput, currentState);

                string stateStr = currentState ? "ON " : "OFF";
                Console.WriteLine($"[OUTPUT] OUT{currentOutput:D2} -> {stateStr}");

                await Task.Delay(TOGGLE_INTERVAL_MS);

                // 如果当前输出关闭了，移动到下一个输出
                if (!currentState)
                {
                    currentOutput = (currentOutput + 1) % OUTPUT_COUNT;
                }
            }
        }
        catch (Exception ex)
        {
            Console.WriteLine($"❌ 错误: {ex.Message}");
        }
    }
}
