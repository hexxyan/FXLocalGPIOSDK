#include "fx_local_gpio_api.h"
#include "drivers/gpio_driver.h"
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>

// --- Filtering: Transferred from EtherCAT SDK ---

// Filter types
typedef enum {
    FX_FILTER_TYPE_NONE = 0,
    FX_FILTER_TYPE_SLIDING_WINDOW = 1,
    FX_FILTER_TYPE_COUNT = 2,
    FX_FILTER_TYPE_TIME_THRESHOLD = 3
} fx_filter_type_t;

// Edge types
typedef enum {
    FX_EDGE_TYPE_BOTH = 0,
    FX_EDGE_TYPE_RISING = 1,
    FX_EDGE_TYPE_FALLING = 2
} fx_edge_type_t;

// Filter configuration
typedef struct {
    fx_filter_type_t type;
    
    // Sliding Window params
    uint32_t window_size_ms;
    uint32_t rising_threshold;
    uint32_t falling_threshold;
    
    // Count/Time params
    uint32_t count_threshold;
    uint32_t time_window_ms;
    uint32_t time_threshold;
    
    fx_edge_type_t edge_type;
} fx_filter_config_t;

// Filter internal state
#define MAX_WINDOW_SIZE 8192
typedef struct {
    // Sliding Window State
    uint8_t samples[MAX_WINDOW_SIZE];
    uint32_t sample_index;
    uint32_t valid_count;
    uint64_t last_sample_time_us;
    uint8_t output_state;
    uint32_t collected_samples;
    
    // Count Filter State
    int32_t last_count_value;
    uint32_t recent_event_count;
    uint64_t window_start_time_us;

    // Time Threshold State
    int current_stable_value;
    int candidate_value;
    uint64_t candidate_time_us;
    int initialized;
} fx_filter_state_t;

typedef struct {
    int pin_index;
    int in_use;
    fx_filter_config_t config;
    fx_filter_state_t state;
} fx_filter_entry_t;

#define MAX_GPIO_PINS 32
static fx_filter_entry_t g_pin_filters[MAX_GPIO_PINS];
static pthread_mutex_t g_filter_mutex = PTHREAD_MUTEX_INITIALIZER;

static gpio_driver_t* current_driver = NULL;

// 驱动声明
extern gpio_driver_t rk3506_driver;       // defined in drivers/rk3506_20I12O_drv.c
extern gpio_driver_t rk3506_remap_driver; // defined in drivers/rk3506_20I12O_remap_drv.c

// 回调状态
static fx_gpio_input_callback_t global_callback = NULL;

// 监控线程状态
static pthread_t monitor_thread;
static bool monitoring_active = false;
static int monitor_interval_ms = 1;
static uint32_t last_input_state = 0;

// 辅助函数：获取微秒级时间戳
static uint64_t get_timestamp_us() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

// --- Filter Algorithm Implementation ---

static int apply_sliding_window_filter(fx_filter_entry_t* entry, int new_value, uint64_t timestamp_us) {
    fx_filter_config_t* config = &entry->config;
    fx_filter_state_t* state = &entry->state;

    uint32_t window_size = config->window_size_ms;
    if (window_size > MAX_WINDOW_SIZE || window_size == 0) window_size = MAX_WINDOW_SIZE;

    // 1ms Sampling
    if (timestamp_us - state->last_sample_time_us >= 1000) {
        if (state->collected_samples >= window_size) {
            if (state->samples[state->sample_index]) state->valid_count--;
        } else {
            state->collected_samples++;
        }

        uint8_t sample = new_value ? 1 : 0;
        state->samples[state->sample_index] = sample;
        if (sample) state->valid_count++;

        state->sample_index = (state->sample_index + 1) % window_size;
        state->last_sample_time_us = timestamp_us;
    }

    uint32_t rising = config->rising_threshold > window_size ? window_size : config->rising_threshold;
    uint32_t falling = config->falling_threshold > window_size ? window_size : config->falling_threshold;

    int changed = 0;
    if (state->output_state == 0) {
        if (state->collected_samples >= rising && state->valid_count >= rising) {
            state->output_state = 1;
            changed = 1;
        }
    } else {
        if (state->valid_count <= falling) {
            state->output_state = 0;
            changed = 1;
        }
    }
    return changed; // Returning 'changed' is not enough, we need the final value logic outside
}

static int apply_count_filter(fx_filter_entry_t* entry, int new_value, uint64_t timestamp_us) {
    fx_filter_config_t* config = &entry->config;
    fx_filter_state_t* state = &entry->state;

    int value_changed = 0;
    int last = state->last_count_value;
    
    switch (config->edge_type) {
        case FX_EDGE_TYPE_RISING:  if (!last && new_value) value_changed = 1; break;
        case FX_EDGE_TYPE_FALLING: if (last && !new_value) value_changed = 1; break;
        default:                   if (last != new_value) value_changed = 1; break;
    }
    state->last_count_value = new_value;

    uint64_t window_us = (uint64_t)config->time_window_ms * 1000;
    if ((timestamp_us - state->window_start_time_us) >= window_us) {
        state->recent_event_count = 0;
        state->window_start_time_us = timestamp_us;
    }

    if (value_changed) state->recent_event_count++;

    if (config->count_threshold > 0 && state->recent_event_count >= config->count_threshold) {
        state->recent_event_count = 0;
        state->window_start_time_us = timestamp_us;
        return 1; // Trigger!
    }
    return 0;
}

static int apply_time_threshold_filter(fx_filter_entry_t* entry, int new_value, uint64_t timestamp_us) {
    fx_filter_config_t* config = &entry->config;
    fx_filter_state_t* state = &entry->state;

    if (!state->initialized) {
        state->current_stable_value = new_value;
        state->initialized = 1;
        return 0;
    }

    if (new_value == state->current_stable_value) {
        state->candidate_value = new_value;
        state->candidate_time_us = 0;
        return 0;
    }

    if (new_value != state->candidate_value) {
        state->candidate_value = new_value;
        state->candidate_time_us = timestamp_us;
    } else {
        if ((timestamp_us - state->candidate_time_us) >= config->time_threshold * 1000) {
            state->current_stable_value = state->candidate_value;
            state->candidate_time_us = 0;
            return 1; // Trigger change
        }
    }
    return 0;
}

// 后台监控线程主函数
static void* monitor_loop(void* arg) {
    uint32_t inputs = 0, outputs = 0;
    
    // 首次读取，建立基准状态
    if (current_driver->get_all(&last_input_state, &outputs) == 0) {
        // 成功
    }

    while (monitoring_active) {
        if (current_driver->get_all(&inputs, &outputs) == 0) {
            uint64_t ts = get_timestamp_us();
            
            // Iterate all 32 pins
            for (int i = 0; i < 32; i++) {
                int raw_val = (inputs >> i) & 1;
                int final_val = raw_val;
                int should_notify = 0;
                
                pthread_mutex_lock(&g_filter_mutex);
                fx_filter_entry_t* filter = &g_pin_filters[i];
                
                if (!filter->in_use || filter->config.type == FX_FILTER_TYPE_NONE) {
                    // No filter: Edge detection based on raw value
                    int last_val = (last_input_state >> i) & 1;
                    if (raw_val != last_val) should_notify = 1;
                } else {
                    // Apply Filter
                    switch (filter->config.type) {
                        case FX_FILTER_TYPE_SLIDING_WINDOW:
                            if (apply_sliding_window_filter(filter, raw_val, ts)) {
                                final_val = filter->state.output_state;
                                should_notify = 1; 
                            }
                            break;
                            
                        case FX_FILTER_TYPE_COUNT:
                            if (apply_count_filter(filter, raw_val, ts)) {
                                should_notify = 1; 
                                // For Count filter, value implies "Triggered"
                                final_val = 1; 
                            }
                            break;

                        case FX_FILTER_TYPE_TIME_THRESHOLD:
                            if (apply_time_threshold_filter(filter, raw_val, ts)) {
                                final_val = filter->state.current_stable_value;
                                should_notify = 1;
                            }
                            break;
                        default: break;
                    }
                }
                
                // Update 'last_input_state' strictly to reflect what we notified
                // But since 'last_input_state' is a bitmask of raw inputs, we need a separate 
                // state tracking for filtered values if we want 100% correctness?
                // Actually, for simple edge detection (NONE filter), we rely on last_input_state.
                // For filters, we rely on internal state.
                pthread_mutex_unlock(&g_filter_mutex);

                if (should_notify && global_callback) {
                    global_callback(i, final_val, ts);
                }
            }
            last_input_state = inputs; // Update RAW state baseline
        }

        usleep(monitor_interval_ms * 1000);
    }
    return NULL;
}

// --- Filter Public API ---

int fx_gpio_configure_filter(int pin_index, int type, uint32_t window_size_ms, 
                             uint32_t rising_threshold, uint32_t falling_threshold,
                             uint32_t count_threshold, uint32_t time_window_ms,
                             uint32_t time_threshold, int edge_type) {
    if (pin_index < 0 || pin_index >= MAX_GPIO_PINS) return -1;
    
    pthread_mutex_lock(&g_filter_mutex);
    
    fx_filter_entry_t* entry = &g_pin_filters[pin_index];
    memset(entry, 0, sizeof(fx_filter_entry_t)); // Reset state completely
    
    entry->pin_index = pin_index;
    entry->in_use = 1;
    entry->config.type = (fx_filter_type_t)type;
    
    // Sliding Window
    entry->config.window_size_ms = window_size_ms;
    entry->config.rising_threshold = rising_threshold;
    entry->config.falling_threshold = falling_threshold;
    
    // Count
    entry->config.count_threshold = count_threshold;
    entry->config.time_window_ms = time_window_ms;
    entry->config.edge_type = (fx_edge_type_t)edge_type;

    // Time Threshold
    entry->config.time_threshold = time_threshold;
    
    // Init state
    entry->state.last_sample_time_us = get_timestamp_us();
    entry->state.window_start_time_us = get_timestamp_us();
    
    pthread_mutex_unlock(&g_filter_mutex);
    return 0;
}

int fx_gpio_remove_filter(int pin_index) {
    if (pin_index < 0 || pin_index >= MAX_GPIO_PINS) return -1;

    pthread_mutex_lock(&g_filter_mutex);
    g_pin_filters[pin_index].in_use = 0;
    g_pin_filters[pin_index].config.type = FX_FILTER_TYPE_NONE;
    pthread_mutex_unlock(&g_filter_mutex);
    
    return 0;
}

int fx_gpio_init(const char* driver_name) {
    if (!driver_name) return -1;

    // 驱动选择逻辑
    if (strcasecmp(driver_name, "rk3506") == 0 || 
        strcasecmp(driver_name, "RK3506_20I12O") == 0) {
        current_driver = &rk3506_driver;
    } else if (strcasecmp(driver_name, "RK3506_20I12O_REMAP") == 0) {
        current_driver = &rk3506_remap_driver;
    } else {
        fprintf(stderr, "[FXLocalGPIO] 未知驱动: %s\n", driver_name);
        return -1; 
    }

    if (current_driver && current_driver->init) {
        return current_driver->init();
    }
    return -1;
}

int fx_gpio_deinit(void) {
    fx_gpio_stop_monitoring();
    
    if (current_driver && current_driver->deinit) {
        return current_driver->deinit();
    }
    return 0;
}

int fx_gpio_set_output(int index, int value) {
    if (!current_driver || !current_driver->set_output) return -1;
    return current_driver->set_output(index, value);
}

int fx_gpio_write_batch(uint32_t mask, uint32_t value) {
    if (!current_driver || !current_driver->set_batch_output) return -1;
    return current_driver->set_batch_output(mask, value);
}

int fx_gpio_get_input(int index) {
    if (!current_driver || !current_driver->get_input) return -1;
    return current_driver->get_input(index);
}

int fx_gpio_read_batch(void) {
    if (!current_driver || !current_driver->get_all) return -1;
    uint32_t inputs = 0;
    if (current_driver->get_all(&inputs, NULL) != 0) return -1;
    return (int)inputs;
}

int fx_gpio_get_all(uint32_t* inputs, uint32_t* outputs) {
    if (!current_driver) return -1;
    return current_driver->get_all(inputs, outputs);
}

int fx_gpio_register_callback(fx_gpio_input_callback_t callback) {
    global_callback = callback;
    return 0;
}

int fx_gpio_start_monitoring(int interval_ms) {
    if (monitoring_active) return 0; // 已在运行
    if (!current_driver) return -1;
    
    monitor_interval_ms = interval_ms > 0 ? interval_ms : 10;
    monitoring_active = true;

    if (pthread_create(&monitor_thread, NULL, monitor_loop, NULL) != 0) {
        monitoring_active = false;
        perror("[FXLocalGPIO] 创建监控线程失败");
        return -errno;
    }

    return 0;
}

int fx_gpio_stop_monitoring(void) {
    if (!monitoring_active) return 0;

    monitoring_active = false;
    pthread_join(monitor_thread, NULL);
    return 0;
}
