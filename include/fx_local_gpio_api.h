#ifndef FX_LOCAL_GPIO_API_H
#define FX_LOCAL_GPIO_API_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// --- 初始化与销毁 ---

/**
 * @brief 初始化 FXLocalGPIO 库
 * @param driver_name 驱动名称（如 "RK3506_20I16O"），不可为 NULL
 * @return 成功返回 0，失败返回负数错误码
 */
int fx_gpio_init(const char* driver_name);

/**
 * @brief 反初始化库并释放资源
 * @return 成功返回 0
 */
int fx_gpio_deinit(void);

// --- 基础 IO 控制 ---

/**
 * @brief 设置单个输出引脚的值
 * @param index 输出索引（从 0 开始）
 * @param value 0 或 1
 * @return 成功返回 0，失败返回负数错误码
 */
int fx_gpio_set_output(int index, int value);

/**
 * @brief 读取单个输入引脚的值
 * @param index 输入索引（从 0 开始）
 * @return 成功返回 0 或 1，失败返回负数错误码
 */
int fx_gpio_get_input(int index);

/**
 * @brief 批量写入多个输出（硬件原子操作）
 * @param mask 位掩码，1 表示要修改该位
 * @param value 目标值
 * @return 成功返回 0
 */
int fx_gpio_write_batch(uint32_t mask, uint32_t value);

/**
 * @brief 批量读取所有输入
 * @return 成功返回输入位掩码，失败返回负数
 */
int fx_gpio_read_batch(void);

/**
 * @brief 一次性获取所有输入和输出状态
 * @param inputs 用于存储输入位掩码的指针
 * @param outputs 用于存储输出位掩码的指针
 * @return 成功返回 0，失败返回负数错误码
 */
int fx_gpio_get_all(uint32_t* inputs, uint32_t* outputs);

// --- 回调与监控 ---

/**
 * @brief 输入变化回调函数类型
 * @param index 发生变化的输入索引
 * @param new_value 新值（0 或 1）
 * @param timestamp_us 时间戳（微秒）
 */
typedef void (*fx_gpio_input_callback_t)(int index, int new_value, uint64_t timestamp_us);

/**
 * @brief 注册输入变化回调函数
 * @param callback 回调函数指针，传入 NULL 可取消注册
 * @return 成功返回 0
 */
int fx_gpio_register_callback(fx_gpio_input_callback_t callback);

/**
 * @brief 启动后台监控线程
 * @param interval_ms 轮询间隔（毫秒），如 1
 * @return 成功返回 0，失败返回负数错误码
 */
int fx_gpio_start_monitoring(int interval_ms);

/**
 * @brief 停止监控线程
 * @return 成功返回 0
 */
int fx_gpio_stop_monitoring(void);

// --- Filter API ---
// Configure filter for a specific pin (0-31)
// type: 0=None, 1=SlidingWindow, 2=Count, 3=TimeThreshold
// edge_type: 0=Both, 1=Rising, 2=Falling
int fx_gpio_configure_filter(int pin_index, int type, uint32_t window_size_ms, 
                             uint32_t rising_threshold, uint32_t falling_threshold,
                             uint32_t count_threshold, uint32_t time_window_ms,
                             uint32_t time_threshold, int edge_type);

int fx_gpio_remove_filter(int pin_index);

#ifdef __cplusplus
}
#endif

#endif // FX_LOCAL_GPIO_API_H
