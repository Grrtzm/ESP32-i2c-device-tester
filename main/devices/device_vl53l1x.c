#include "device_registry.h"
#include "i2c_app.h"
#include <stdio.h>
#include "vl53l1x.h"

#define VL53L1X_ADDR 0x29
#define VL53L1X_EXPECTED_ID 0xEACC

static bool detect(uint8_t addr)
{
    if (addr != VL53L1X_ADDR) return false;

    vl53l1x_t sensor = {0};
    if (vl53l1x_init(&sensor, app_i2c_bus(), addr) != ESP_OK) return false;

    uint16_t id = 0;
    if (vl53l1x_get_sensor_id(&sensor, &id) != ESP_OK) return false;

    return id == VL53L1X_EXPECTED_ID;
}

static esp_err_t read_vl53l1x(uint8_t addr, char *out, size_t len)
{
    vl53l1x_t sensor = {0};

    esp_err_t err = vl53l1x_init(&sensor, app_i2c_bus(), addr);
    if (err != ESP_OK) {
        snprintf(out, len, "VL53L1X init failed");
        return err;
    }

    uint16_t id = 0;
    err = vl53l1x_get_sensor_id(&sensor, &id);
    if (err != ESP_OK) {
        snprintf(out, len, "VL53L1X ID read failed");
        return err;
    }

    if (id != VL53L1X_EXPECTED_ID) {
        snprintf(out, len,
                 "0x29 device is not VL53L1X\nRead ID: 0x%04X\nExpected: 0x%04X",
                 id, VL53L1X_EXPECTED_ID);
        return ESP_ERR_NOT_FOUND;
    }

    err = vl53l1x_sensor_init(&sensor);
    if (err != ESP_OK) {
        snprintf(out, len, "VL53L1X sensor init failed\nID: 0x%04X", id);
        return err;
    }

    ESP_ERROR_CHECK_WITHOUT_ABORT(vl53l1x_config_long_100ms(&sensor));
    ESP_ERROR_CHECK_WITHOUT_ABORT(vl53l1x_set_macro_timing(&sensor, 16));
    ESP_ERROR_CHECK_WITHOUT_ABORT(vl53l1x_set_intermeasurement_ms(&sensor, 100));

    err = vl53l1x_start(&sensor);
    if (err != ESP_OK) {
        snprintf(out, len, "VL53L1X start failed\nID: 0x%04X", id);
        return err;
    }

    vl53l1x_result_t r = {0};
    err = vl53l1x_read(&sensor, &r, 500);
    if (err != ESP_OK) {
        snprintf(out, len, "VL53L1X read timeout/error\nID: 0x%04X", id);
        return err;
    }

    snprintf(out, len,
             "VL53L1X\nID: 0x%04X\nDistance: %u mm\nStatus: %u",
             id, (unsigned)r.distance_mm, (unsigned)r.status);
    return ESP_OK;
}

const device_driver_t DEVICE_VL53L1X = {
    VL53L1X_ADDR, DEV_VL53L1X, "VL53L1X ToF", detect, read_vl53l1x
};
