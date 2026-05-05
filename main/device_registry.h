#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define DEVICE_TEXT_LEN 192

typedef enum {
    DEV_UNKNOWN = 0,
    DEV_SCD30,
    DEV_SPS30,
    DEV_GY87_MPU6050,
    DEV_GY87_HMC5883L,
    DEV_GY87_QMC5883L,
    DEV_GY87_BMP180,
    DEV_VL53L1X,
    DEV_VL53L7CX,
    DEV_AHT20,
    DEV_BMP280,
    DEV_SSD1306,
} device_type_t;

typedef struct {
    uint8_t address;
    device_type_t type;
    const char *name;
    char summary[DEVICE_TEXT_LEN];
} device_info_t; //found_device_t;

typedef esp_err_t (*device_read_fn_t)(uint8_t addr, char *out, size_t out_len);

typedef struct {
    uint8_t addr;
    device_type_t type;
    const char *name;
    bool (*detect)(uint8_t addr);
    device_read_fn_t read;
} device_driver_t;

// int device_registry_identify(uint8_t addr, found_device_t *out, int max_out);
// esp_err_t device_registry_read(const found_device_t *dev, char *out, size_t out_len);
int device_registry_identify(uint8_t address, device_info_t *out, int max_out);
esp_err_t device_registry_read(const device_info_t *dev, char *out, size_t out_len);
const char *device_type_name(device_type_t t);

/* Device drivers */
extern const device_driver_t DEVICE_AHT20;
extern const device_driver_t DEVICE_BMP280;
extern const device_driver_t DEVICE_SCD30;
extern const device_driver_t DEVICE_SPS30;
extern const device_driver_t DEVICE_SSD1306;
extern const device_driver_t DEVICE_VL53L1X;
extern const device_driver_t DEVICE_VL53L7CX;
extern const device_driver_t DEVICE_GY87_MPU6050;
extern const device_driver_t DEVICE_GY87_HMC5883L;
extern const device_driver_t DEVICE_GY87_QMC5883L;
extern const device_driver_t DEVICE_GY87_BMP180;
