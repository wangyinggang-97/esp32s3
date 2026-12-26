#pragma once

#include <stdbool.h>
#include "driver/i2c_master.h"
#include "driver/gpio.h"

// ATK-DNESP32S3 V1.1. J1 is the DE-mode RGB header, not an 8080 bus.
#define LCD_WIDTH 480
#define LCD_HEIGHT 272
#define LCD_DE 4
#define LCD_PCLK 5
#define LCD_CLOCK_HZ 8000000
// G2..G5 on J1 also reach ES8388. Only the I2S peripheral may drive them.
// I2S signals will physically appear on the four least significant green bits.
#define LCD_DATA_PINS {17,16,15,7,6, -1,-1,-1,-1,8,18, 45,48,47,21,14}

#define BOARD_SDA 41
#define BOARD_SCL 42
#define TOUCH_SDA 39
#define TOUCH_SCL 38
#define TOUCH_INT 40
#define AUDIO_MCLK 3
#define AUDIO_BCLK 46
#define AUDIO_WS 9
#define AUDIO_DOUT 10
#define SD_MOSI 11
#define SD_SCLK 12
#define SD_MISO 13
#define SD_CS 2

esp_err_t board_init(void);
i2c_master_bus_handle_t board_bus(void);
esp_err_t board_backlight(bool on);
esp_err_t board_touch_reset(bool asserted);
esp_err_t board_speaker(bool on);
