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

static const int RK3506_INPUT_MAP[32] = {
    0, 1, 2, 3, 4, 5,       // I00-I05 -> Phy 0-5
    12, 13, 14, 15,         // I06-I09 -> Phy 12-15
    6, 7, 8, 9, 10, 11,     // I10-I15 -> Phy 6-11
    16, 17, 18, 19,         // I16-I19 -> Phy 16-19
    // Remaining pins map 1:1 or unused
    20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
};

// 单点读
static int rk3506_get_input(int index) {
    if (fd < 0) return -ENODEV;
    if (index < 0 || index >= 32) return -EINVAL;

    // Remap user index to physical index
    uint32_t phy_index = RK3506_INPUT_MAP[index];
    
    // For ioctl, we pass the physical bit index
    uint32_t val = phy_index; 
    if (ioctl(fd, GPIO_IOC_GET_INPUT_BIT, &val) < 0) {
        return -errno;
    }
    return val; // 返回 0 或 1
}

// 获取全部状态
static int rk3506_get_all(uint32_t* inputs, uint32_t* outputs) {
    if (fd < 0) return -ENODEV;

    struct gpio_io_status status;
    if (ioctl(fd, GPIO_IOC_GET_STATUS, &status) < 0) {
        return -errno;
    }
    
    if (inputs) {
        uint32_t raw_inputs = status.inputs;
        uint32_t mapped_inputs = 0;
        
        // Reconstruct inputs bitmask based on user mapping
        // Bit 'i' in mapped_inputs corresponds to User Index 'i' (Enclosure I00..Ixx)
        // We look at bit 'map[i]' in raw_inputs
        for (int i = 0; i < 32; i++) {
            if (raw_inputs & (1U << RK3506_INPUT_MAP[i])) {
                mapped_inputs |= (1U << i);
            }
        }
        *inputs = mapped_inputs;
    }
    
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
