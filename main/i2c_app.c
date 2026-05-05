#include "i2c_app.h"
#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "i2c_app";
static i2c_master_bus_handle_t s_bus;

esp_err_t app_i2c_init(void)
{
    if (s_bus) return ESP_OK;
    i2c_master_bus_config_t cfg = {
        .i2c_port = APP_I2C_PORT,
        .sda_io_num = APP_I2C_SDA_GPIO,
        .scl_io_num = APP_I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_LOGI(TAG, "I2C SDA=%d SCL=%d Hz=%u", APP_I2C_SDA_GPIO, APP_I2C_SCL_GPIO, APP_I2C_FREQ_HZ);
    return i2c_new_master_bus(&cfg, &s_bus);
}

i2c_master_bus_handle_t app_i2c_bus(void) { return s_bus; }

esp_err_t app_i2c_probe(uint8_t addr7, uint32_t timeout_ms)
{
    return i2c_master_probe(s_bus, addr7, timeout_ms);
}

esp_err_t app_i2c_add_device(uint8_t addr7, uint32_t hz, i2c_master_dev_handle_t *out)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr7,
        .scl_speed_hz = hz ? hz : APP_I2C_FREQ_HZ,
    };
    return i2c_master_bus_add_device(s_bus, &dev_cfg, out);
}

esp_err_t app_i2c_write(uint8_t addr7, const uint8_t *data, size_t len)
{
    i2c_master_dev_handle_t dev = NULL;

    esp_err_t err = app_i2c_add_device(addr7, APP_I2C_FREQ_HZ, &dev);
    if (err != ESP_OK) return err;

    err = i2c_master_transmit(dev, data, len, pdMS_TO_TICKS(1000));

    i2c_master_bus_rm_device(dev);
    return err;
}

esp_err_t app_i2c_read(uint8_t addr7, uint8_t *data, size_t len)
{
    i2c_master_dev_handle_t dev = NULL;

    esp_err_t err = app_i2c_add_device(addr7, APP_I2C_FREQ_HZ, &dev);
    if (err != ESP_OK) return err;

    err = i2c_master_receive(dev, data, len, pdMS_TO_TICKS(1000));

    i2c_master_bus_rm_device(dev);
    return err;
}

esp_err_t app_i2c_write_read(uint8_t addr7, const uint8_t *w, size_t wlen,
                             uint8_t *r, size_t rlen)
{
    i2c_master_dev_handle_t dev = NULL;

    esp_err_t err = app_i2c_add_device(addr7, APP_I2C_FREQ_HZ, &dev);
    if (err != ESP_OK) return err;

    err = i2c_master_transmit_receive(dev, w, wlen, r, rlen, pdMS_TO_TICKS(1000));

    i2c_master_bus_rm_device(dev);
    return err;
}

esp_err_t app_i2c_with_device(uint8_t addr7,
                              esp_err_t (*fn)(i2c_master_dev_handle_t dev, void *ctx),
                              void *ctx)
{
    i2c_master_dev_handle_t dev = NULL;

    esp_err_t err = app_i2c_add_device(addr7, APP_I2C_FREQ_HZ, &dev);
    if (err != ESP_OK) {
        return err;
    }

    err = fn(dev, ctx);

    i2c_master_bus_rm_device(dev);
    return err;
}