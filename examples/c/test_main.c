#include <stdio.h>
#include <unistd.h>
#include "fx_local_gpio_api.h"

void on_input_change(int index, int value, uint64_t timestamp) {
    printf("[Callback] Input %d changed to %d at %llu us\n", index, value, timestamp);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <driver_name>\n", argv[0]);
        fprintf(stderr, "Available drivers: RK3506_20I12O\n");
        return 1;
    }

    const char *driver_name = argv[1];
    printf("Initializing FXLocalGPIO with driver: %s...\n", driver_name);
    
    if (fx_gpio_init(driver_name) != 0) {
        fprintf(stderr, "Failed to init!\n");
        return 1;
    }

    printf("Registering callback...\n");
    fx_gpio_register_callback(on_input_change);

    printf("Starting monitoring (Interval: 100ms)...\n");
    fx_gpio_start_monitoring(100);

    printf("Toggling Out0 every second. Press Ctrl+C to stop.\n");
    int val = 0;
    while (1) {
        val = !val;
        fx_gpio_set_output(0, val);
        printf("Set Out0 = %d\n", val);
        
        // Also read Input 0 manually
        int in0 = fx_gpio_get_input(0);
        printf("Manual Read In0 = %d\n", in0);

        sleep(1);
    }

    fx_gpio_deinit();
    return 0;
}
