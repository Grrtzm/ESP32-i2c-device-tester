#include "device_registry.h"
#include <stdio.h>
#include <string.h>

static const device_driver_t *drivers[] = {
    &DEVICE_VL53L1X,      // 0x29, try low-cost ID first
    &DEVICE_VL53L7CX,     // 0x29, heavier init if needed
    &DEVICE_AHT20,
    &DEVICE_SSD1306,
    &DEVICE_SCD30,
    &DEVICE_SPS30,
    &DEVICE_BMP280,
    &DEVICE_GY87_MPU6050,
    &DEVICE_GY87_HMC5883L,
    &DEVICE_GY87_QMC5883L,
    &DEVICE_GY87_BMP180,
};

const char *device_type_name(device_type_t t)
{
    switch (t) {
        case DEV_SCD30:         return "Sensirion SCD30 CO2";
        case DEV_SPS30:         return "SensirionSPS30 PM";
        case DEV_GY87_MPU6050:  return "GY-87 MPU6050 gyro";
        case DEV_GY87_HMC5883L: return "GY-87 HMC5883 comp";
        case DEV_GY87_BMP180:   return "GY-87 BMP180 temp.";
        case DEV_VL53L1X:       return "VL53L1X ToF";
        case DEV_VL53L7CX:      return "VL53L7CX 8x8 ToF";
        case DEV_AHT20:         return "AHT20 temp/humidity";
        case DEV_BMP280:        return "BMP280 temp/pressur";
        case DEV_SSD1306:       return "SSD1306 OLED";
        default:                return "Unknown I2C device";
    }
}

int device_registry_identify(uint8_t addr, device_info_t *out, int max_out)
{
    int n = 0;
    for (size_t i = 0; i < sizeof(drivers) / sizeof(drivers[0]) && n < max_out; i++) {
        const device_driver_t *d = drivers[i];
        if (d->addr != addr) continue;
        if (!d->detect || d->detect(addr)) {
            out[n].address = addr;
            out[n].type = d->type;
            out[n].name = d->name;
            snprintf(out[n].summary, sizeof(out[n].summary), "0x%02X  %s", addr, d->name);
            n++;
        }
    }
    if (n == 0 && max_out > 0) {
        out[0].address = addr;
        out[0].type = DEV_UNKNOWN;
        out[0].name = "Unknown I2C device";
        snprintf(out[0].summary, sizeof(out[0].summary), "0x%02X  Unknown I2C device", addr);
        n = 1;
    }
    return n;
}

esp_err_t device_registry_read(const device_info_t *dev, char *out, size_t out_len)
{
    for (size_t i = 0; i < sizeof(drivers) / sizeof(drivers[0]); i++) {
        const device_driver_t *d = drivers[i];
        if (d->addr == dev->address && d->type == dev->type && d->read) {
            return d->read(dev->address, out, out_len);
        }
    }
    snprintf(out, out_len, "0x%02X\n%s\nNo reader implemented.", dev->address, dev->name);
    return ESP_ERR_NOT_SUPPORTED;
}
