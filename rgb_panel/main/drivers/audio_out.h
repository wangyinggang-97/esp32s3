#pragma once
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"

// Prepare the DAC before the RGB driver claims GPIO14.
esp_err_t audio_out_init(void);
esp_err_t audio_out_check_bus(void);
esp_err_t audio_out_test(void);
esp_err_t audio_out_write(const int16_t *pcm, size_t frames, unsigned channels,
                          unsigned sample_rate, unsigned volume);
void audio_out_stop(void);
