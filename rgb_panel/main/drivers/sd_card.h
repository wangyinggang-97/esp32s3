#pragma once
#include "esp_err.h"

#define SD_ROOT "/sdcard"
esp_err_t sd_card_remount(void);
