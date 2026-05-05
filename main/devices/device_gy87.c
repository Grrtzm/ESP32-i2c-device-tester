#include "device_registry.h"
#include "i2c_app.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include <stdint.h>

static bool detect_mpu(uint8_t addr)
{
    if (addr != 0x68 && addr != 0x69)
        return false;
    uint8_t reg = 0x75, id = 0;
    if (app_i2c_write_read(addr, &reg, 1, &id, 1) != ESP_OK)
        return false;
    return id == 0x68 || id == 0x69;
}

static esp_err_t read_mpu(uint8_t addr, char *out, size_t len)
{
    uint8_t wake[] = {0x6B, 0x00};
    app_i2c_write(addr, wake, 2);
    vTaskDelay(pdMS_TO_TICKS(50));

    // Disable MPU6050 I2C master mode
    uint8_t user_ctrl[] = {0x6A, 0x00};
    app_i2c_write(addr, user_ctrl, 2);
    vTaskDelay(pdMS_TO_TICKS(10));

    // Enable bypass mode: external magnetometer appears on main I2C bus
    uint8_t bypass[] = {0x37, 0x02};
    app_i2c_write(addr, bypass, 2);
    vTaskDelay(pdMS_TO_TICKS(50));

    uint8_t reg = 0x3B, b[14] = {0};
    esp_err_t err = app_i2c_write_read(addr, &reg, 1, b, sizeof(b));
    if (err != ESP_OK)
    {
        snprintf(out, len, "MPU6050 read failed");
        return err;
    }
    int16_t ax = (b[0] << 8) | b[1];
    int16_t ay = (b[2] << 8) | b[3];
    int16_t az = (b[4] << 8) | b[5];
    int16_t temp = (b[6] << 8) | b[7];
    snprintf(out, len, "Accel raw:\nX:%d Y:%d Z:%d\nTemp: %.1f C", ax, ay, az, temp / 340.0f + 36.53f);
    return ESP_OK;
}

static bool detect_hmc(uint8_t addr)
{
    if (addr != 0x1E)
        return false;

    // --- ENABLE BYPASS VIA MPU6050 ---
    uint8_t bypass[] = {0x37, 0x02}; // INT_PIN_CFG, I2C_BYPASS_EN
    app_i2c_write(0x68, bypass, 2);

    vTaskDelay(pdMS_TO_TICKS(10));

    // --- NU PAS HMC DETECTIE ---
    uint8_t reg = 0x0A;
    uint8_t id[3] = {0};

    if (app_i2c_write_read(addr, &reg, 1, id, 3) != ESP_OK)
        return false;

    return id[0] == 'H' && id[1] == '4' && id[2] == '3';
}

static bool detect_qmc(uint8_t addr)
{
    return addr == 0x0D;
}

static esp_err_t read_qmc(uint8_t addr, char *out, size_t len)
{
    // Continuous mode, 200 Hz, 8G, 512 OSR
    uint8_t cfg[] = {0x09, 0x1D};
    app_i2c_write(addr, cfg, 2);

    vTaskDelay(pdMS_TO_TICKS(20));

    uint8_t reg = 0x00;
    uint8_t b[6] = {0};

    esp_err_t err = app_i2c_write_read(addr, &reg, 1, b, sizeof(b));
    if (err != ESP_OK) {
        snprintf(out, len, "QMC5883L read failed");
        return err;
    }

    // QMC5883L is little-endian: X_L, X_H, Y_L, Y_H, Z_L, Z_H
    int16_t x = (int16_t)((b[1] << 8) | b[0]);
    int16_t y = (int16_t)((b[3] << 8) | b[2]);
    int16_t z = (int16_t)((b[5] << 8) | b[4]);

    snprintf(out, len,
             "QMC5883L compass\n"
             "X: %d\n"
             "Y: %d\n"
             "Z: %d",
             x, y, z);

    return ESP_OK;
}

static esp_err_t read_hmc(uint8_t addr, char *out, size_t len)
{
    uint8_t cfg1[] = {0x00, 0x70};
    app_i2c_write(addr, cfg1, 2);
    uint8_t cfg2[] = {0x01, 0x20};
    app_i2c_write(addr, cfg2, 2);
    uint8_t mode[] = {0x02, 0x00};
    app_i2c_write(addr, mode, 2);
    uint8_t reg = 0x03, b[6] = {0};
    esp_err_t err = app_i2c_write_read(addr, &reg, 1, b, sizeof(b));
    if (err != ESP_OK)
    {
        snprintf(out, len, "HMC5883L read failed");
        return err;
    }
    int16_t x = (b[0] << 8) | b[1];
    int16_t z = (b[2] << 8) | b[3];
    int16_t y = (b[4] << 8) | b[5];
    snprintf(out, len, "Magnetometer raw:\nX:%d Y:%d Z:%d", x, y, z);
    return ESP_OK;
}

static bool detect_bmp180(uint8_t addr)
{
    if (addr != 0x77)
        return false;
    uint8_t reg = 0xD0, id = 0;
    if (app_i2c_write_read(addr, &reg, 1, &id, 1) != ESP_OK)
        return false;
    return id == 0x55;
}

static esp_err_t read_s16_be(uint8_t reg, int16_t *value)
{
    uint8_t b[2];
    esp_err_t err = app_i2c_write_read(0x77, &reg, 1, b, 2);
    if (err != ESP_OK)
        return err;

    *value = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
    return ESP_OK;
}

static esp_err_t read_u16_be(uint8_t reg, uint16_t *value)
{
    uint8_t b[2];
    esp_err_t err = app_i2c_write_read(0x77, &reg, 1, b, 2);
    if (err != ESP_OK)
        return err;

    *value = ((uint16_t)b[0] << 8) | b[1];
    return ESP_OK;
}

static esp_err_t read_bmp180(uint8_t addr, char *out, size_t len)
{
    if (addr != 0x77)
    {
        snprintf(out, len, "Not BMP180");
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t reg = 0xD0;
    uint8_t id = 0;

    esp_err_t err = app_i2c_write_read(addr, &reg, 1, &id, 1);
    if (err != ESP_OK)
    {
        snprintf(out, len, "BMP180 ID read failed");
        return err;
    }

    if (id != 0x55)
    {
        snprintf(out, len, "Not BMP180\nID: 0x%02X", id);
        return ESP_ERR_INVALID_RESPONSE;
    }

    int16_t AC1, AC2, AC3, B1, B2, MB, MC, MD;
    uint16_t AC4, AC5, AC6;

    read_s16_be(0xAA, &AC1);
    read_s16_be(0xAC, &AC2);
    read_s16_be(0xAE, &AC3);
    read_u16_be(0xB0, &AC4);
    read_u16_be(0xB2, &AC5);
    read_u16_be(0xB4, &AC6);
    read_s16_be(0xB6, &B1);
    read_s16_be(0xB8, &B2);
    read_s16_be(0xBA, &MB);
    read_s16_be(0xBC, &MC);
    read_s16_be(0xBE, &MD);

    uint8_t temp_cmd[] = {0xF4, 0x2E};
    err = app_i2c_write(addr, temp_cmd, sizeof(temp_cmd));
    if (err != ESP_OK)
    {
        snprintf(out, len, "BMP180 temp cmd failed");
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(5));

    uint16_t UT;
    err = read_u16_be(0xF6, &UT);
    if (err != ESP_OK)
    {
        snprintf(out, len, "BMP180 temp read failed");
        return err;
    }

    int32_t X1 = (((int32_t)UT - AC6) * AC5) >> 15;
    int32_t X2 = ((int32_t)MC << 11) / (X1 + MD);
    int32_t B5 = X1 + X2;
    int32_t T = (B5 + 8) >> 4;

    uint8_t press_cmd[] = {0xF4, 0x34}; // OSS = 0
    err = app_i2c_write(addr, press_cmd, sizeof(press_cmd));
    if (err != ESP_OK)
    {
        snprintf(out, len, "BMP180 press cmd failed");
        return err;
    }

    vTaskDelay(pdMS_TO_TICKS(5));

    uint16_t UP;
    err = read_u16_be(0xF6, &UP);
    if (err != ESP_OK)
    {
        snprintf(out, len, "BMP180 press read failed");
        return err;
    }

    int32_t B6 = B5 - 4000;
    X1 = (B2 * ((B6 * B6) >> 12)) >> 11;
    X2 = (AC2 * B6) >> 11;
    int32_t X3 = X1 + X2;
    int32_t B3 = (((int32_t)AC1 * 4 + X3) + 2) >> 2;

    X1 = (AC3 * B6) >> 13;
    X2 = (B1 * ((B6 * B6) >> 12)) >> 16;
    X3 = ((X1 + X2) + 2) >> 2;

    uint32_t B4 = ((uint32_t)AC4 * (uint32_t)(X3 + 32768)) >> 15;
    uint32_t B7 = ((uint32_t)UP - B3) * 50000;

    int32_t p;
    if (B7 < 0x80000000)
    {
        p = (B7 * 2) / B4;
    }
    else
    {
        p = (B7 / B4) * 2;
    }

    X1 = (p >> 8) * (p >> 8);
    X1 = (X1 * 3038) >> 16;
    X2 = (-7357 * p) >> 16;
    p = p + ((X1 + X2 + 3791) >> 4);

    snprintf(out, len,
             "BMP180\n"
             "Temp: %.1f C\n"
             "Pressure: %.1f hPa",
             T / 10.0f,
             p / 100.0f);

    return ESP_OK;
}

const device_driver_t DEVICE_GY87_MPU6050 = {0x68, DEV_GY87_MPU6050, "MPU6050 accel/gyro", detect_mpu, read_mpu};
const device_driver_t DEVICE_GY87_HMC5883L = {0x1E, DEV_GY87_HMC5883L, "HMC5883L compass", detect_hmc, read_hmc};
const device_driver_t DEVICE_GY87_QMC5883L = {0x0D, DEV_GY87_QMC5883L, "QMC5883L compass", detect_qmc, read_qmc};
const device_driver_t DEVICE_GY87_BMP180 = {0x77, DEV_GY87_BMP180, "BMP180 pressure", detect_bmp180, read_bmp180};
