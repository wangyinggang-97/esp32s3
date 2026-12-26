#pragma once
#include "esp_err.h"

#define TRACK_LIMIT 512
typedef struct {
    unsigned count;
    char *path[TRACK_LIMIT];
} library_t;

esp_err_t library_scan(library_t *lib, const char *root);
void library_clear(library_t *lib);
