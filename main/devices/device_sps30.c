#include "device_registry.h"
#include "i2c_app.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#define SPS30_ADDR 0x69

static const char *TAG = "device_sps30";

static bool detect(uint8_t addr)
{
    return addr == SPS30_ADDR;
}

static uint8_t crc8_word(const uint8_t *data)
{
    uint8_t crc = 0xFF;

    for (int i = 0; i < 2; i++) {
        crc ^= data[i];

        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x80)
                ? (uint8_t)((crc << 1) ^ 0x31)
                : (uint8_t)(crc << 1);
        }
    }

    return crc;
}

static bool check_word_crc(const uint8_t *p)
{
    return crc8_word(p) == p[2];
}

static float sps30_float(const uint8_t *p)
{
    uint32_t u =
        ((uint32_t)p[0] << 24) |
        ((uint32_t)p[1] << 16) |
        ((uint32_t)p[3] << 8)  |
        ((uint32_t)p[4]);

    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static esp_err_t sps30_cmd_read(uint8_t addr,
                                uint16_t cmd,
                                uint8_t *data,
                                size_t len,
                                uint32_t delay_ms)
{
    uint8_t cmd_buf[2] = {
        (uint8_t)(cmd >> 8),
        (uint8_t)(cmd & 0xFF)
    };

    esp_err_t err = app_i2c_write(addr, cmd_buf, sizeof(cmd_buf));
    if (err != ESP_OK) {
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(delay_ms));

    return app_i2c_read(addr, data, len);
}

static esp_err_t sps30_start_measurement(uint8_t addr)
{
    /*
       SPS30 start measurement:
       command 0x0010
       argument 0x0300 = IEEE754 float output
       CRC(03 00) = 0xAC
    */
    uint8_t start[] = {0x00, 0x10, 0x03, 0x00, 0xAC};

    ESP_LOGI(TAG, "Start measurement");

    return app_i2c_write(addr, start, sizeof(start));
}

static esp_err_t sps30_data_ready(uint8_t addr, bool *ready)
{
    uint8_t b[3] = {0};

    esp_err_t err = sps30_cmd_read(addr, 0x0202, b, sizeof(b), 5);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "data-ready read failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "data-ready raw: %02X %02X %02X", b[0], b[1], b[2]);

    if (!check_word_crc(b)) {
        ESP_LOGE(TAG, "data-ready CRC error");
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t value = ((uint16_t)b[0] << 8) | b[1];
    *ready = (value != 0);

    return ESP_OK;
}

static esp_err_t sps30_read_values(uint8_t addr,
                                   float *pm1,
                                   float *pm25,
                                   float *pm4,
                                   float *pm10)
{
    /*
       Read measured values command 0x0300.
       Returns 10 floats = 60 bytes.
       Every float is:
       word1_hi word1_lo crc word2_hi word2_lo crc

       Float order:
       0 mass concentration PM1.0
       1 mass concentration PM2.5
       2 mass concentration PM4.0
       3 mass concentration PM10
       ...
    */
    uint8_t b[60] = {0};

    esp_err_t err = sps30_cmd_read(addr, 0x0300, b, sizeof(b), 5);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "measurement read failed: %s", esp_err_to_name(err));
        return err;
    }

    for (int i = 0; i < 60; i += 3) {
        if (!check_word_crc(&b[i])) {
            ESP_LOGE(TAG, "CRC error at word %d", i / 3);
            return ESP_ERR_INVALID_CRC;
        }
    }

    *pm1  = sps30_float(&b[0]);
    *pm25 = sps30_float(&b[6]);
    *pm4  = sps30_float(&b[12]);
    *pm10 = sps30_float(&b[18]);

    if (!isfinite(*pm1) || !isfinite(*pm25) ||
        !isfinite(*pm4) || !isfinite(*pm10)) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}

static esp_err_t read_sps30(uint8_t addr, char *out, size_t len)
{
    esp_err_t err = sps30_start_measurement(addr);
    if (err != ESP_OK) {
        snprintf(out, len, "SPS30 start failed");
        return err;
    }

    bool ready = false;

    for (int i = 0; i < 20; i++) {
        vTaskDelay(pdMS_TO_TICKS(500));

        err = sps30_data_ready(addr, &ready);
        if (err == ESP_OK && ready) {
            break;
        }
    }

    if (!ready) {
        snprintf(out, len,
                 "SPS30 found\n"
                 "No data ready\n"
                 "Wait and press S2");
        return ESP_ERR_TIMEOUT;
    }

    float pm1 = 0.0f;
    float pm25 = 0.0f;
    float pm4 = 0.0f;
    float pm10 = 0.0f;

    err = sps30_read_values(addr, &pm1, &pm25, &pm4, &pm10);
    if (err != ESP_OK) {
        snprintf(out, len,
                 "SPS30 read failed:\n%s",
                 esp_err_to_name(err));
        return err;
    }

    snprintf(out, len,
             "SPS30 PM\nPM1.0: %.1f ug/m3\n"
             "PM2.5: %.1f ug/m3\n"
             "PM4.0: %.1f ug/m3\n"
             "PM10: %.1f ug/m3",
             pm1, pm25, pm4, pm10);

    return ESP_OK;
}

const device_driver_t DEVICE_SPS30 = {
    SPS30_ADDR,
    DEV_SPS30,
    "SPS30 PM",
    detect,
    read_sps30
};