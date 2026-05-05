#include "device_registry.h"
#include "i2c_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>
#include "vl53l7cx_api.h"
#include "platform.h"

#define VL53L7CX_ADDR 0x29
static VL53L7CX_Configuration dev;
static bool initialized;

static bool detect(uint8_t addr)
{
    if (addr != VL53L7CX_ADDR) return false;
    uint8_t is_alive = 0;
    memset(&dev, 0, sizeof(dev));
    i2c_device_config_t dev_cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 1000000 };
    if (i2c_master_bus_add_device(app_i2c_bus(), &dev_cfg, &dev.platform.handle) != ESP_OK) return false;
    uint8_t st = vl53l7cx_is_alive(&dev, &is_alive);
    return st == 0 && is_alive;
}

static esp_err_t read_vl53l7cx(uint8_t addr, char *out, size_t len)
{
    if (!initialized) {
        memset(&dev, 0, sizeof(dev));
        i2c_device_config_t dev_cfg = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = 1000000 };
        esp_err_t e = i2c_master_bus_add_device(app_i2c_bus(), &dev_cfg, &dev.platform.handle);
        if (e != ESP_OK) { snprintf(out, len, "VL53L7CX bus add failed"); return e; }
        uint8_t alive = 0;
        if (vl53l7cx_is_alive(&dev, &alive) || !alive) { snprintf(out, len, "VL53L7CX not alive"); return ESP_FAIL; }
        if (vl53l7cx_init(&dev)) { snprintf(out, len, "VL53L7CX init failed"); return ESP_FAIL; }
        vl53l7cx_set_resolution(&dev, VL53L7CX_RESOLUTION_8X8);
        vl53l7cx_set_ranging_frequency_hz(&dev, 2);
        vl53l7cx_start_ranging(&dev);
        initialized = true;
    }
    VL53L7CX_ResultsData results;
    uint8_t ready = 0;
    for (int i=0; i<20 && !ready; i++) { vl53l7cx_check_data_ready(&dev, &ready); vTaskDelay(pdMS_TO_TICKS(100)); }
    if (!ready) { snprintf(out, len, "VL53L7CX no data ready"); return ESP_ERR_TIMEOUT; }
    if (vl53l7cx_get_ranging_data(&dev, &results)) { snprintf(out, len, "VL53L7CX read failed"); return ESP_FAIL; }
    snprintf(out, len, "8x8 ToF detected\nZone[0] distance:\n%d mm", results.distance_mm[0]);
    return ESP_OK;
}

const device_driver_t DEVICE_VL53L7CX = { VL53L7CX_ADDR, DEV_VL53L7CX, "VL53L7CX 8x8 ToF", detect, read_vl53l7cx };
