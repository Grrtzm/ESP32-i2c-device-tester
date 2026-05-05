#pragma once
#include <stdint.h>
#include "device_registry.h"

void ui_init_with_boot(void);
void ui_show_no_devices(void);
void ui_show_single_device(const device_info_t *dev);
void ui_show_device_list(const device_info_t *devices, size_t count, size_t selected);
void ui_show_device_details(const device_info_t *dev);
void ui_show_message(const char *title, const char *message);
void ui_show_device_reading(const device_info_t *dev, const char *reading);