#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t app_i2c_init(void);
i2c_master_bus_handle_t app_i2c_bus(void);
esp_err_t app_i2c_probe(uint8_t addr7, uint32_t timeout_ms);
esp_err_t app_i2c_add_device(uint8_t addr7, uint32_t hz, i2c_master_dev_handle_t *out);
esp_err_t app_i2c_write(uint8_t addr7, const uint8_t *data, size_t len);
esp_err_t app_i2c_read(uint8_t addr7, uint8_t *data, size_t len);
esp_err_t app_i2c_write_read(uint8_t addr7, const uint8_t *w, size_t wlen, uint8_t *r, size_t rlen);

esp_err_t app_i2c_with_device(uint8_t addr7,
                              esp_err_t (*fn)(i2c_master_dev_handle_t dev, void *ctx),
                              void *ctx);