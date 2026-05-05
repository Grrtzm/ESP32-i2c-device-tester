#include "device_registry.h"
#include "i2c_app.h"

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>

#define SCD30_ADDR 0x61

static const char *TAG = "device_scd30";

typedef struct {
    char *out;
    size_t len;
} scd30_ctx_t;

static bool detect(uint8_t addr)
{
    return addr == SCD30_ADDR;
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

static float scd30_float(const uint8_t *p)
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

static esp_err_t scd30_write(i2c_master_dev_handle_t dev, const uint8_t *data, size_t len)
{
    return i2c_master_transmit(dev, data, len, pdMS_TO_TICKS(1000));
}

static esp_err_t scd30_read(i2c_master_dev_handle_t dev, uint8_t *data, size_t len)
{
    return i2c_master_receive(dev, data, len, pdMS_TO_TICKS(1000));
}

static esp_err_t scd30_cmd_read(i2c_master_dev_handle_t dev,
                                uint16_t cmd,
                                uint8_t *data,
                                size_t len,
                                uint32_t delay_ms)
{
    uint8_t cmd_buf[2] = {
        (uint8_t)(cmd >> 8),
        (uint8_t)(cmd & 0xFF)
    };

    esp_err_t err = scd30_write(dev, cmd_buf, sizeof(cmd_buf));
    if (err != ESP_OK) {
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(delay_ms));

    return scd30_read(dev, data, len);
}

static esp_err_t scd30_start_continuous(i2c_master_dev_handle_t dev)
{
    uint8_t start[] = {
        0x00, 0x10,   // command: start continuous measurement
        0x00, 0x00,   // pressure compensation disabled
        0x81          // CRC for 00 00
    };

    ESP_LOGI(TAG, "Start continuous measurement");

    return scd30_write(dev, start, sizeof(start));
}

static esp_err_t scd30_stop_continuous(i2c_master_dev_handle_t dev)
{
    uint8_t stop[] = {0x01, 0x04};

    ESP_LOGI(TAG, "Stop continuous measurement");

    return scd30_write(dev, stop, sizeof(stop));
}

static esp_err_t scd30_soft_reset(i2c_master_dev_handle_t dev)
{
    uint8_t reset[] = {0xD3, 0x04};

    ESP_LOGI(TAG, "Soft reset");

    return scd30_write(dev, reset, sizeof(reset));
}

static esp_err_t scd30_data_ready(i2c_master_dev_handle_t dev, bool *ready)
{
    uint8_t b[3] = {0};

    esp_err_t err = scd30_cmd_read(dev, 0x0202, b, sizeof(b), 10);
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
    *ready = (value == 1);

    ESP_LOGI(TAG, "data-ready value=%u ready=%d", value, *ready);

    return ESP_OK;
}

static esp_err_t scd30_read_measurement(i2c_master_dev_handle_t dev,
                                        float *co2,
                                        float *temp,
                                        float *rh)
{
    uint8_t b[18] = {0};

    ESP_LOGI(TAG, "Read measurement");

    esp_err_t err = scd30_cmd_read(dev, 0x0300, b, sizeof(b), 10);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "measurement read failed: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOG_BUFFER_HEX(TAG, b, sizeof(b));

    for (int i = 0; i < 18; i += 3) {
        if (!check_word_crc(&b[i])) {
            ESP_LOGE(TAG, "measurement CRC error at word %d", i / 3);
            return ESP_ERR_INVALID_CRC;
        }
    }

    *co2  = scd30_float(&b[0]);
    *temp = scd30_float(&b[6]);
    *rh   = scd30_float(&b[12]);

    if (!isfinite(*co2) || !isfinite(*temp) || !isfinite(*rh)) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}

static esp_err_t scd30_sequence(i2c_master_dev_handle_t dev, void *arg)
{
    scd30_ctx_t *ctx = (scd30_ctx_t *)arg;
    esp_err_t err;

    /*
       Tijdens debuggen expliciet resetten.
       Later kun je dit eventueel weghalen, zodat de sensor continu blijft meten.
    */
    scd30_stop_continuous(dev);
    vTaskDelay(pdMS_TO_TICKS(100));

    scd30_soft_reset(dev);
    vTaskDelay(pdMS_TO_TICKS(2500));

    err = scd30_start_continuous(dev);
    if (err != ESP_OK) {
        snprintf(ctx->out, ctx->len, "SCD30 start failed");
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(5000));

    bool ready = false;

    for (int i = 0; i < 20; i++) {
        err = scd30_data_ready(dev, &ready);

        if (err == ESP_OK && ready) {
            break;
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }

    if (!ready) {
        snprintf(ctx->out, ctx->len,
                 "SCD30 found\n"
                 "No data ready\n"
                 "Try again");
        return ESP_ERR_TIMEOUT;
    }

    float co2 = 0.0f;
    float temp = 0.0f;
    float rh = 0.0f;

    err = scd30_read_measurement(dev, &co2, &temp, &rh);
    if (err != ESP_OK) {
        snprintf(ctx->out, ctx->len,
                 "SCD30 read failed:\n%s",
                 esp_err_to_name(err));
        return err;
    }

    snprintf(ctx->out, ctx->len,
             "CO2: %.0f ppm\n"
             "Temp: %.1f C\n"
             "RH: %.1f %%",
             co2, temp, rh);

    return ESP_OK;
}

static esp_err_t read_scd30(uint8_t addr, char *out, size_t len)
{
    scd30_ctx_t ctx = {
        .out = out,
        .len = len
    };

    return app_i2c_with_device(addr, scd30_sequence, &ctx);
}

const device_driver_t DEVICE_SCD30 = {
    SCD30_ADDR,
    DEV_SCD30,
    "SCD30 CO2 (Slow!! 20s)",
    detect,
    read_scd30
};