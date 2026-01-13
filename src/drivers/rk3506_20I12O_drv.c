#include "gpio_driver.h"
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <errno.h>

// 复用 gpio_ctrl.c 中的定义
#define DEVICE_PATH "/dev/gpio-ctrl"

#define GPIO_IOC_MAGIC  'I'
struct gpio_io_status {
    uint32_t inputs;
    uint32_t outputs;
};

#define GPIO_IOC_GET_STATUS     _IOR(GPIO_IOC_MAGIC, 1, struct gpio_io_status)
#define GPIO_IOC_SET_OUTPUTS    _IOW(GPIO_IOC_MAGIC, 2, struct gpio_output_set)
#define GPIO_IOC_SET_OUTPUT_BIT _IOW(GPIO_IOC_MAGIC, 3, uint32_t)
#define GPIO_IOC_GET_INPUT_BIT  _IOWR(GPIO_IOC_MAGIC, 4, uint32_t)

struct gpio_output_set {
    uint32_t mask;
    uint32_t values;
};

static int fd = -1;

// 初始化：打开设备节点
static int rk3506_init(void) {
    if (fd >= 0) return 0; // 已打开

    fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("[FXLocalGPIO] 打开 /dev/gpio-ctrl 失败");
        return -errno;
    }
    return 0;
}

// 反初始化：关闭设备节点
static int rk3506_deinit(void) {
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
    return 0;
}

// 单点写：低 16 位 = 索引，第 16 位 = 值
static int rk3506_set_output(int index, int value) {
    if (fd < 0) return -ENODEV;
    
    uint32_t set_value = (index & 0xFFFF) | ((value & 1) << 16);
    if (ioctl(fd, GPIO_IOC_SET_OUTPUT_BIT, &set_value) < 0) {
        return -errno;
    }
    return 0;
}

// 批量写：使用 GPIO_IOC_SET_OUTPUTS IOCTL（硬件原子操作）
static int rk3506_set_batch_output(uint32_t mask, uint32_t value) {
    if (fd < 0) return -ENODEV;
    
    struct gpio_output_set outset;
    outset.mask = mask;
    outset.values = value;

    if (ioctl(fd, GPIO_IOC_SET_OUTPUTS, &outset) < 0) {
        return -errno;
    }
    return 0;
}

// 输入信号反相处理说明:
// 硬件采用 NPN 型传感器 + 上拉电阻设计 (Active Low)
// 无信号时 GPIO = 1 (高电平), 有信号时 GPIO = 0 (低电平)
// 为提供直观的应用层语义 (有信号=1, 无信号=0), SDK 在此处做取反处理

// 单点读
static int rk3506_get_input(int index) {
    if (fd < 0) return -ENODEV;
    if (index < 0 || index >= 32) return -EINVAL;

    uint32_t val = index; 
    if (ioctl(fd, GPIO_IOC_GET_INPUT_BIT, &val) < 0) {
        return -errno;
    }
    // 反相: 硬件 Active Low → 应用层 Active High
    return val ? 0 : 1;
}

// 获取全部状态
static int rk3506_get_all(uint32_t* inputs, uint32_t* outputs) {
    if (fd < 0) return -ENODEV;

    struct gpio_io_status status;
    if (ioctl(fd, GPIO_IOC_GET_STATUS, &status) < 0) {
        return -errno;
    }
    
    // 输入信号反相 (Active Low → Active High)
    if (inputs) *inputs = ~status.inputs;
    if (outputs) *outputs = status.outputs;
    return 0;
}

// 驱动结构体注册
gpio_driver_t rk3506_driver = {
    .name = "RK3506_20I12O",
    .init = rk3506_init,
    .deinit = rk3506_deinit,
    .set_output = rk3506_set_output,
    .set_batch_output = rk3506_set_batch_output,
    .get_input = rk3506_get_input,
    .get_all = rk3506_get_all
};
