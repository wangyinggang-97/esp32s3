#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

esp_err_t display_init(bool red_msb_available);
// End coordinates are exclusive.
esp_err_t display_write(int x1, int y1, int x2, int y2, const void *rgb565);
