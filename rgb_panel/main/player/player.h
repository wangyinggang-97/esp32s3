#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

typedef enum {
    SCANNING, NO_CARD, NO_TRACKS, READY, PLAYING, PAUSED,
    BAD_TRACK, READ_FAILED, AUDIO_FAILED, TESTING
} player_mode_t;

typedef struct {
    player_mode_t mode;
    unsigned index, count, volume, position, elapsed, duration;
    unsigned revision;
    bool mp3;
} player_state_t;

typedef enum { CMD_PLAY_PAUSE, CMD_PREVIOUS, CMD_NEXT, CMD_PLAY_INDEX,
               CMD_VOLUME, CMD_SEEK, CMD_RESCAN, CMD_TEST } player_action_t;

esp_err_t player_start(bool audio_ready);
bool player_send(player_action_t action, unsigned value);
player_state_t player_snapshot(void);
void player_title(unsigned index, char *buffer, size_t size);
