#ifndef GPIO_DRIVER_H
#define GPIO_DRIVER_H

#include <stdint.h>

// 底层驱动接口定义（硬件抽象层）
typedef struct {
    const char* name;                                          // 驱动名称
    int (*init)(void);                                         // 初始化
    int (*deinit)(void);                                       // 反初始化
    int (*set_output)(int index, int value);                   // 单点写
    int (*set_batch_output)(uint32_t mask, uint32_t value);    // 批量写（位掩码）
    int (*get_input)(int index);                               // 单点读
    int (*get_all)(uint32_t* inputs, uint32_t* outputs);       // 获取全部状态
} gpio_driver_t;

// 驱动注册（内部使用）
extern gpio_driver_t rk3506_driver;

#endif // GPIO_DRIVER_H
