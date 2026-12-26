#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    uint32_t start, bytes;
    unsigned rate, channels; // determined by the decoder for MP3
    bool mp3;
} media_info_t;

bool media_supported(const char *path);
bool media_probe(FILE *file, const char *path, media_info_t *info);
uint32_t media_offset(const media_info_t *info, unsigned permille);
// Locate a complete MPEG Layer III frame in a window read after a seek.
bool media_mp3_sync(const uint8_t *buf, size_t len, size_t *skip);
unsigned media_mp3_duration(const uint8_t *buf, size_t len, uint32_t bytes);
unsigned media_bitrate_duration(uint32_t bytes, unsigned bitrate);
