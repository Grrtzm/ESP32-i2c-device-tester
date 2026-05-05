#include "buttons.h"
#include "app_config.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static bool s1_prev, s2_prev;
static TickType_t s2_down_tick;
static bool s2_long_sent;

static bool raw_pressed(gpio_num_t gpio)
{
    int v = gpio_get_level(gpio);
#if APP_BTN_ACTIVE_LOW
    return v == 0;
#else
    return v != 0;
#endif
}

void buttons_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << APP_BTN_S1_GPIO) | (1ULL << APP_BTN_S2_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    s1_prev = raw_pressed(APP_BTN_S1_GPIO);
    s2_prev = raw_pressed(APP_BTN_S2_GPIO);
}

button_event_t buttons_poll(void)
{
    bool s1 = raw_pressed(APP_BTN_S1_GPIO);
    bool s2 = raw_pressed(APP_BTN_S2_GPIO);
    TickType_t now = xTaskGetTickCount();

    button_event_t ev = BTN_EVENT_NONE;

    if (s1_prev && !s1) ev = BTN_EVENT_S1_SHORT;

    if (!s2_prev && s2) {
        s2_down_tick = now;
        s2_long_sent = false;
    }
    if (s2 && !s2_long_sent && (now - s2_down_tick) >= pdMS_TO_TICKS(APP_LONG_PRESS_MS)) {
        s2_long_sent = true;
        ev = BTN_EVENT_S2_LONG;
    }
    if (s2_prev && !s2 && !s2_long_sent) ev = BTN_EVENT_S2_SHORT;

    s1_prev = s1;
    s2_prev = s2;
    return ev;
}
