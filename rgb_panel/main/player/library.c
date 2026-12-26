#include "library.h"
#include "media.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#define MAX_PATH_BYTES 1024
#define MAX_DEPTH 4

static int compare_path(const void *a, const void *b)
{
    return strcasecmp(*(const char *const *)a, *(const char *const *)b);
}

void library_clear(library_t *lib)
{
    while (lib->count) free(lib->path[--lib->count]);
}

static esp_err_t walk(library_t *lib, char *path, unsigned depth)
{
    size_t prefix = strlen(path);
    DIR *dir = opendir(path);
    if (!dir) return ESP_FAIL;
    esp_err_t result = ESP_OK;
    while (lib->count < TRACK_LIMIT) {
        errno = 0;
        struct dirent *e = readdir(dir);
        if (!e) {
            if (errno) result = ESP_FAIL;
            break;
        }
        if (e->d_name[0] == '.' || !strcasecmp(e->d_name, "System Volume Information") ||
            !strcasecmp(e->d_name, "$RECYCLE.BIN")) continue;
        size_t bytes = strlen(e->d_name) + 1;
        if (prefix + 1 + bytes > MAX_PATH_BYTES) continue;
        path[prefix] = '/';
        memcpy(path + prefix + 1, e->d_name, bytes);
        bool folder = e->d_type == DT_DIR;
        if (e->d_type == DT_UNKNOWN) {
            struct stat st;
            folder = !stat(path, &st) && S_ISDIR(st.st_mode);
        }
        if (folder && depth < MAX_DEPTH) {
            esp_err_t err = walk(lib, path, depth + 1);
            if (err == ESP_ERR_NO_MEM) { result = err; break; }
            if (err != ESP_OK) ESP_LOGW("library", "Skipped %s", path);
        } else if (!folder && media_supported(path)) {
            char *s = heap_caps_malloc(prefix + 1 + bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!s) { result = ESP_ERR_NO_MEM; break; }
            memcpy(s, path, prefix + 1 + bytes);
            lib->path[lib->count++] = s;
        }
        path[prefix] = 0;
    }
    path[prefix] = 0;
    closedir(dir);
    return result;
}

esp_err_t library_scan(library_t *lib, const char *root)
{
    if (strlen(root) >= MAX_PATH_BYTES) return ESP_ERR_INVALID_ARG;
    char path[MAX_PATH_BYTES];
    strcpy(path, root);
    esp_err_t result = walk(lib, path, 0);
    qsort(lib->path, lib->count, sizeof(char *), compare_path);
    ESP_LOGI("library", "%u tracks%s", lib->count, lib->count == TRACK_LIMIT ? " (limit)" : "");
    return result;
}
