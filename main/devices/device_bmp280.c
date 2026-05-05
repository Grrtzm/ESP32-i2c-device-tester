#include "device_registry.h"
#include "i2c_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdint.h>

#define BMP280_ADDR 0x77

typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
} bmp280_calib_t;

static uint16_t u16le(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static int16_t  s16le(const uint8_t *p) { return (int16_t)u16le(p); }

static bool detect(uint8_t addr)
{
    if (addr != BMP280_ADDR) return false;
    uint8_t reg = 0xD0, id = 0;
    if (app_i2c_write_read(addr, &reg, 1, &id, 1) != ESP_OK) return false;
    return id == 0x58 || id == 0x56 || id == 0x57 || id == 0x60; // BMP280 variants / BME280
}

static esp_err_t read_calib(uint8_t addr, bmp280_calib_t *c)
{
    uint8_t reg = 0x88;
    uint8_t b[24] = {0};
    esp_err_t err = app_i2c_write_read(addr, &reg, 1, b, sizeof(b));
    if (err != ESP_OK) return err;

    c->dig_T1 = u16le(&b[0]);
    c->dig_T2 = s16le(&b[2]);
    c->dig_T3 = s16le(&b[4]);
    c->dig_P1 = u16le(&b[6]);
    c->dig_P2 = s16le(&b[8]);
    c->dig_P3 = s16le(&b[10]);
    c->dig_P4 = s16le(&b[12]);
    c->dig_P5 = s16le(&b[14]);
    c->dig_P6 = s16le(&b[16]);
    c->dig_P7 = s16le(&b[18]);
    c->dig_P8 = s16le(&b[20]);
    c->dig_P9 = s16le(&b[22]);
    return ESP_OK;
}

static esp_err_t read_bmp280(uint8_t addr, char *out, size_t len)
{
    uint8_t reg = 0xD0, id = 0;
    esp_err_t err = app_i2c_write_read(addr, &reg, 1, &id, 1);
    if (err != ESP_OK) {
        snprintf(out, len, "BMP280 ID read failed");
        return err;
    }

    bmp280_calib_t c = {0};
    err = read_calib(addr, &c);
    if (err != ESP_OK) {
        snprintf(out, len, "BMP280 calibration read failed\nID: 0x%02X", id);
        return err;
    }

    // normal mode, temp x1, pressure x1
    uint8_t ctrl[] = {0xF4, 0x27};
    err = app_i2c_write(addr, ctrl, sizeof(ctrl));
    if (err != ESP_OK) {
        snprintf(out, len, "BMP280 ctrl_meas write failed");
        return err;
    }

    uint8_t cfg[] = {0xF5, 0xA0};
    (void)app_i2c_write(addr, cfg, sizeof(cfg));
    vTaskDelay(pdMS_TO_TICKS(50));

    reg = 0xF7;
    uint8_t d[6] = {0};
    err = app_i2c_write_read(addr, &reg, 1, d, sizeof(d));
    if (err != ESP_OK) {
        snprintf(out, len, "BMP280 measurement read failed");
        return err;
    }

    int32_t adc_P = ((int32_t)d[0] << 12) | ((int32_t)d[1] << 4) | (d[2] >> 4);
    int32_t adc_T = ((int32_t)d[3] << 12) | ((int32_t)d[4] << 4) | (d[5] >> 4);

    double var1 = (((double)adc_T) / 16384.0 - ((double)c.dig_T1) / 1024.0) * ((double)c.dig_T2);
    double var2 = ((((double)adc_T) / 131072.0 - ((double)c.dig_T1) / 8192.0) *
                   (((double)adc_T) / 131072.0 - ((double)c.dig_T1) / 8192.0)) * ((double)c.dig_T3);
    double t_fine = var1 + var2;
    double temp_c = t_fine / 5120.0;

    var1 = (t_fine / 2.0) - 64000.0;
    var2 = var1 * var1 * ((double)c.dig_P6) / 32768.0;
    var2 = var2 + var1 * ((double)c.dig_P5) * 2.0;
    var2 = (var2 / 4.0) + (((double)c.dig_P4) * 65536.0);
    var1 = (((double)c.dig_P3) * var1 * var1 / 524288.0 + ((double)c.dig_P2) * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * ((double)c.dig_P1);

    if (var1 == 0.0) {
        snprintf(out, len, "BMP280 compensation failed\nID: 0x%02X", id);
        return ESP_FAIL;
    }

    double p = 1048576.0 - (double)adc_P;
    p = (p - (var2 / 4096.0)) * 6250.0 / var1;
    var1 = ((double)c.dig_P9) * p * p / 2147483648.0;
    var2 = p * ((double)c.dig_P8) / 32768.0;
    p = p + (var1 + var2 + ((double)c.dig_P7)) / 16.0;

    snprintf(out, len,
             "%s\nID: 0x%02X\nTemperature: %.1f C\nPressure: %.1f hPa",
             (id == 0x60) ? "BME280/BMP280-compatible" : "BMP280",
             id, temp_c, p / 100.0);
    return ESP_OK;
}

const device_driver_t DEVICE_BMP280 = {
    BMP280_ADDR, DEV_BMP280, "BMP280 temp/press", detect, read_bmp280
};
