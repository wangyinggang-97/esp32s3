#pragma once
#include "media.h"
#include "esp_err.h"

// Single-owner stream. Output stays valid until the next read / seek / close.
typedef struct {
    const int16_t *samples;
    unsigned frames, channels, rate;
} pcm_block_t;

typedef struct {
    FILE *file;
    media_info_t media;
    void *decoder;
    uint32_t pos, used, available;
    uint64_t played;
    uint32_t elapsed, duration;
    uint8_t input[4096];
    int16_t pcm[1152 * 2];
} stream_t;

esp_err_t stream_init(void);
esp_err_t stream_open(stream_t *s, const char *path);
esp_err_t stream_seek(stream_t *s, unsigned permille);
// ESP_ERR_NOT_FOUND denotes clean end-of-track.
esp_err_t stream_next(stream_t *s, pcm_block_t *out);
void stream_close(stream_t *s);
