#include "ui_app.h"

#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "bsp/esp-bsp.h"
#include "bsp/display.h"

#include "lvgl.h"
#include "cat_img.h"

static const char *TAG = "ui_app";

static lv_obj_t *screen;
static lv_obj_t *title_label;
static lv_obj_t *body_label;
static lv_obj_t *hint_label;

static void ui_lock(void)
{
    bsp_display_lock(0);
}

static void ui_unlock(void)
{
    bsp_display_unlock();
}

void ui_init_with_boot(void)
{
    lv_display_t *disp = bsp_display_start();
    if (disp == NULL)
    {
        ESP_LOGE(TAG, "bsp_display_start() failed");
        return;
    }

    bsp_display_backlight_on();

    ui_lock();

    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
    lv_obj_set_style_text_color(lv_screen_active(), lv_color_hex(0x00FF00), 0);

    lv_obj_t *img = lv_img_create(lv_screen_active());
    lv_img_set_src(img, &cat_img);
    lv_obj_center(img);

    ui_unlock();

    vTaskDelay(pdMS_TO_TICKS(5000));

    ui_lock();

    lv_obj_clean(lv_screen_active());

    screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_text_color(screen, lv_color_hex(0x00FF00), 0);

    title_label = lv_label_create(screen);
    lv_label_set_text(title_label, "ACS I2C Scanner");
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0x00FF00), 0);

    body_label = lv_label_create(screen);
    lv_label_set_long_mode(body_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(body_label, 220);
    lv_obj_align(body_label, LV_ALIGN_TOP_LEFT, 6, 26);
    lv_obj_set_style_text_color(body_label, lv_color_hex(0x00FF00), 0);
    lv_label_set_text(body_label, "Scanning I2C bus...");

    hint_label = lv_label_create(screen);
    lv_label_set_long_mode(hint_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(hint_label, 220);
    lv_obj_align(hint_label, LV_ALIGN_BOTTOM_LEFT, 6, -4);
    lv_obj_set_style_text_color(hint_label, lv_color_hex(0x00FF00), 0);
    lv_label_set_text(hint_label, "S2: Select / read    S1: Back");

    ui_unlock();
}

void ui_show_no_devices(void)
{
    ui_lock();

    lv_label_set_text(title_label, "No I2C devices found");
    lv_label_set_text(
        body_label,
        "Check wiring:\n"
        "+3.3V -> VCC\n"
        "GND   -> GND\n"
        "SCL   -> GPIO22\n"
        "SDA   -> GPIO21\n\n"
        "Scanner speed: 100 kHz");
    lv_label_set_text(hint_label, "Connect a module and reset.");

    ui_unlock();
}

void ui_show_single_device(const device_info_t *dev)
{
    if (dev == NULL)
    {
        return;
    }

    char text[512];

    snprintf(
        text,
        sizeof(text),
        "Address: 0x%02X\n"
        "Type: %s\n\n"
        "%s",
        dev->address,
        dev->name,
        dev->summary);

    ui_lock();

    lv_label_set_text(title_label, "One I2C device found");
    lv_label_set_text(body_label, text);
    lv_label_set_text(hint_label, "S2 long press: read device");

    ui_unlock();
}

void ui_show_device_list(const device_info_t *devices, size_t count, size_t selected)
{
    char text[768];
    text[0] = '\0';

    const size_t visible_rows = 4;   // past op jouw scherm
    size_t start = 0;

    if (count > visible_rows) {
        if (selected >= visible_rows) {
            start = selected - visible_rows + 1;
        }

        if (start + visible_rows > count) {
            start = count - visible_rows;
        }
    }

    size_t end = start + visible_rows;
    if (end > count) {
        end = count;
    }

    if (start > 0) {
        strlcat(text, "...\n", sizeof(text));
    }

    for (size_t i = start; i < end; i++) {
        char line[96];

        snprintf(
            line,
            sizeof(line),
            "%c 0x%02X %s\n",
            (i == selected) ? '>' : ' ',
            devices[i].address,
            devices[i].name
        );

        strlcat(text, line, sizeof(text));
    }

    if (end < count) {
        strlcat(text, "...\n", sizeof(text));
    }

    char title[64];
    snprintf(title, sizeof(title), "I2C devices %u/%u",
             (unsigned)(selected + 1),
             (unsigned)count);

    ui_lock();

    lv_label_set_text(title_label, title);
    lv_label_set_text(body_label, text);
    lv_label_set_text(hint_label, "S2: Next / long: read");

    ui_unlock();
}

void ui_show_device_details(const device_info_t *dev)
{
    if (dev == NULL)
    {
        return;
    }

    char text[768];

    snprintf(
        text,
        sizeof(text),
        "Address: 0x%02X\n"
        "Device: %s\n\n"
        "%s",
        dev->address,
        dev->name,
        dev->summary);

    ui_lock();

    lv_label_set_text(title_label, "Device details");
    lv_label_set_text(body_label, text);
    lv_label_set_text(hint_label, "S1: Back    S2: Refresh");

    ui_unlock();
}

void ui_show_message(const char *title, const char *message)
{
    ui_lock();

    lv_label_set_text(title_label, title ? title : "");
    lv_label_set_text(body_label, message ? message : "");
    lv_label_set_text(hint_label, "S1: Back");

    ui_unlock();
}

void ui_show_device_reading(const device_info_t *dev, const char *reading)
{
    if (dev == NULL)
        return;

    char text[512];

    snprintf(
        text,
        sizeof(text),
        // "%s\n0x%02X\n\n%s",
        "i2c addr. 0x%02X: %s",
        // dev->name,
        dev->address,
        reading ? reading : "No data");

    ui_lock();

    lv_label_set_text(title_label, "Device Reading");
    lv_label_set_text(body_label, text);
    lv_label_set_text(hint_label, "S1: Back   S2: Refresh data");

    ui_unlock();
}
