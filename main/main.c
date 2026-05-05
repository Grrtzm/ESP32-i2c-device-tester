#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "app_config.h"
#include "i2c_app.h"
#include "buttons.h"
#include "ui_app.h"
#include "device_registry.h"

static const char *TAG = "ESP32_ACS_I2C_Scanner";
static device_info_t devices[APP_MAX_DEVICES];
static int device_count;
static int selected;

typedef enum
{
    SCREEN_NONE,
    SCREEN_LIST,
    SCREEN_SINGLE,
    SCREEN_DETAIL
} screen_t;
static screen_t screen;

static void scan_bus(void)
{
    device_count = 0;
    selected = 0;
    ESP_LOGI(TAG, "Scanning I2C bus at 100 kHz");

    for (uint8_t addr = 0x03; addr <= 0x77 && device_count < APP_MAX_DEVICES; addr++)
    {
        if (app_i2c_probe(addr, 50) == ESP_OK)
        {
            ESP_LOGI(TAG, "Found 0x%02X", addr);
            // found_device_t tmp[4];
            device_info_t tmp[4];
            int n = device_registry_identify(addr, tmp, 4);
            for (int i = 0; i < n && device_count < APP_MAX_DEVICES; i++)
            {
                devices[device_count++] = tmp[i];
            }
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

static void show_after_scan(void)
{
    if (device_count == 0)
    {
        screen = SCREEN_NONE;
        ui_show_no_devices();
    }
    else if (device_count == 1)
    {
        char text[DEVICE_TEXT_LEN];
        device_registry_read(&devices[0], text, sizeof(text));
        screen = SCREEN_SINGLE;
        ui_show_single_device(&devices[0]);
    }
    else
    {
        screen = SCREEN_LIST;
        ui_show_device_list(devices, device_count, selected);
    }
}

void app_main(void)
{
    ui_init_with_boot();
    ESP_ERROR_CHECK(app_i2c_init());
    buttons_init();

    scan_bus();
    show_after_scan();

    while (1)
    {
        button_event_t ev = buttons_poll();
        if (ev == BTN_EVENT_S1_SHORT)
        {
            scan_bus();
            show_after_scan();
        }
        else if (screen == SCREEN_LIST && ev == BTN_EVENT_S2_SHORT)
        {
            selected = (selected + 1) % device_count;
            ui_show_device_list(devices, device_count, selected);
        }
        else if ((screen == SCREEN_LIST && ev == BTN_EVENT_S2_LONG) ||
                 (screen == SCREEN_SINGLE && ev == BTN_EVENT_S2_SHORT) ||
                 (screen == SCREEN_SINGLE && ev == BTN_EVENT_S2_LONG) ||
                 (screen == SCREEN_DETAIL && ev == BTN_EVENT_S2_SHORT))
        {

            int idx = (screen == SCREEN_SINGLE) ? 0 : selected;

            char text[DEVICE_TEXT_LEN] = {0};

            esp_err_t err = device_registry_read(&devices[idx], text, sizeof(text));

            if (err != ESP_OK && text[0] == '\0')
            {
                snprintf(text, sizeof(text), "Read failed: %s", esp_err_to_name(err));
            }

            screen = SCREEN_DETAIL;
            // ui_show_device_details(&devices[idx]);
            char reading[512] = {0};
            err = device_registry_read(&devices[selected], reading, sizeof(reading));
            if (err != ESP_OK)
            {
                snprintf(reading, sizeof(reading), "Read failed: %s", esp_err_to_name(err));
            }
            ui_show_device_reading(&devices[selected], reading);
        }
        vTaskDelay(pdMS_TO_TICKS(25));
    }
}
