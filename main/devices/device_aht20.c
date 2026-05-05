#include "device_registry.h"
#include "i2c_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>

#define AHT20_ADDR 0x38
#define AHT20_STATUS_BUSY      0x80
#define AHT20_STATUS_CALIBRATED 0x08

static bool detect(uint8_t addr)
{
    if (addr != AHT20_ADDR) return false;
    uint8_t cmd = 0x71;      // status read
    uint8_t status = 0;
    return app_i2c_write_read(addr, &cmd, 1, &status, 1) == ESP_OK;
}

static esp_err_t wait_not_busy(uint8_t addr, uint32_t timeout_ms, uint8_t *status_out)
{
    uint8_t cmd = 0x71;
    uint8_t status = 0;
    const int step_ms = 10;
    for (uint32_t t = 0; t < timeout_ms; t += step_ms) {
        esp_err_t err = app_i2c_write_read(addr, &cmd, 1, &status, 1);
        if (err != ESP_OK) return err;
        if ((status & AHT20_STATUS_BUSY) == 0) {
            if (status_out) *status_out = status;
            return ESP_OK;
        }
        vTaskDelay(pdMS_TO_TICKS(step_ms));
    }
    if (status_out) *status_out = status;
    return ESP_ERR_TIMEOUT;
}

static esp_err_t read_aht20(uint8_t addr, char *out, size_t len)
{
    uint8_t status = 0;
    esp_err_t err = wait_not_busy(addr, 100, &status);
    if (err != ESP_OK) {
        snprintf(out, len, "AHT20 busy / status failed");
        return err;
    }

    if ((status & AHT20_STATUS_CALIBRATED) == 0) {
        uint8_t init[] = {0xBE, 0x08, 0x00};
        err = app_i2c_write(addr, init, sizeof(init));
        if (err != ESP_OK) {
            snprintf(out, len, "AHT20 init failed");
            return err;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    uint8_t trig[] = {0xAC, 0x33, 0x00};
    err = app_i2c_write(addr, trig, sizeof(trig));
    if (err != ESP_OK) {
        snprintf(out, len, "AHT20 trigger failed");
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(80));

    uint8_t b[7] = {0};
    err = app_i2c_read(addr, b, sizeof(b));
    if (err != ESP_OK) {
        snprintf(out, len, "AHT20 read failed");
        return err;
    }

    if (b[0] & AHT20_STATUS_BUSY) {
        snprintf(out, len, "AHT20 still busy\nStatus: 0x%02X", b[0]);
        return ESP_ERR_TIMEOUT;
    }

    uint32_t raw_h = ((uint32_t)b[1] << 12) | ((uint32_t)b[2] << 4) | ((uint32_t)b[3] >> 4);
    uint32_t raw_t = (((uint32_t)b[3] & 0x0F) << 16) | ((uint32_t)b[4] << 8) | b[5];

    float rh = raw_h * 100.0f / 1048576.0f;
    float tc = raw_t * 200.0f / 1048576.0f - 50.0f;

    snprintf(out, len,
             "AHT20\nStatus: 0x%02X\nTemperature: %.1f C\nHumidity: %.1f %%",
             b[0], tc, rh);
    return ESP_OK;
}

const device_driver_t DEVICE_AHT20 = {
    AHT20_ADDR, DEV_AHT20, "AHT20 temp/humidity", detect, read_aht20
};
