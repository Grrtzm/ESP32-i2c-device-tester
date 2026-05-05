#pragma once
#include <stdbool.h>

typedef enum {
    BTN_EVENT_NONE = 0,
    BTN_EVENT_S1_SHORT,
    BTN_EVENT_S2_SHORT,
    BTN_EVENT_S2_LONG,
} button_event_t;

void buttons_init(void);
button_event_t buttons_poll(void);
