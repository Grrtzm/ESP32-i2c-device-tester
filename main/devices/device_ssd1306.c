#include "device_registry.h"
#include "i2c_app.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>

#define SSD1306_ADDR 0x3C

static bool detect(uint8_t addr) { return addr == SSD1306_ADDR; }

static void cmd(uint8_t addr, uint8_t c) { uint8_t b[2] = {0x00, c}; app_i2c_write(addr, b, 2); }
static void data(uint8_t addr, const uint8_t *d, size_t n)
{
    uint8_t buf[17]; buf[0] = 0x40;
    while (n) { size_t k = n > 16 ? 16 : n; memcpy(&buf[1], d, k); app_i2c_write(addr, buf, k + 1); d += k; n -= k; }
}

static const uint8_t font5x7[][5] = {
 [' ']={0,0,0,0,0}, ['!']={0,0,0x5F,0,0}, ['A']={0x7E,0x11,0x11,0x11,0x7E}, ['C']={0x3E,0x41,0x41,0x41,0x22},
 ['H']={0x7F,0x08,0x08,0x08,0x7F}, ['S']={0x46,0x49,0x49,0x49,0x31}, ['e']={0x38,0x54,0x54,0x54,0x18},
 ['l']={0x00,0x41,0x7F,0x40,0x00}, ['o']={0x38,0x44,0x44,0x44,0x38},
};

static void draw_text(uint8_t addr, const char *s)
{
    cmd(addr, 0xB2); cmd(addr, 0x00); cmd(addr, 0x10);
    while (*s) { uint8_t ch = (uint8_t)*s++; uint8_t glyph[6] = {0,0,0,0,0,0}; if (ch < 128) memcpy(glyph, font5x7[ch], 5); data(addr, glyph, 6); }
}

static esp_err_t read_ssd1306(uint8_t addr, char *out, size_t len)
{
    uint8_t init[] = {0xAE,0x20,0x00,0xB0,0xC8,0x00,0x10,0x40,0x81,0x7F,0xA1,0xA6,0xA8,0x3F,0xA4,0xD3,0x00,0xD5,0x80,0xD9,0xF1,0xDA,0x12,0xDB,0x40,0x8D,0x14,0xAF};
    for (size_t i=0;i<sizeof(init);i++) cmd(addr, init[i]);
    uint8_t zero[128]; memset(zero, 0, sizeof(zero));
    for (int page=0;page<8;page++){ cmd(addr, 0xB0+page); cmd(addr,0x00); cmd(addr,0x10); data(addr, zero, 128); }
    draw_text(addr, "Hello ACS!");
    snprintf(out, len, "SSD1306 initialized.\nExternal OLED shows:\nHello ACS!");
    return ESP_OK;
}

const device_driver_t DEVICE_SSD1306 = { SSD1306_ADDR, DEV_SSD1306, "SSD1306 OLED", detect, read_ssd1306 };
