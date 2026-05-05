#pragma once

#include "driver/gpio.h"
#include "driver/i2c_master.h"

#define APP_I2C_PORT       I2C_NUM_0
#define APP_I2C_SDA_GPIO   GPIO_NUM_21
#define APP_I2C_SCL_GPIO   GPIO_NUM_22
#define APP_I2C_FREQ_HZ    100000U

#define APP_BTN_S1_GPIO    GPIO_NUM_0  // lower right button: Back / rescan
#define APP_BTN_S2_GPIO    GPIO_NUM_35   // upper right button: Select / long press read
#define APP_BTN_ACTIVE_LOW 1
#define APP_LONG_PRESS_MS  900

#define APP_MAX_DEVICES    16
#define APP_TEXT_GREEN     0x00FF00
#define APP_BG_BLACK       0x000000
