#include "player.h"
#include "stream.h"
#include "library.h"
#include "sd_card.h"
#include "audio_out.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include <string.h>
#include <strings.h>

typedef struct { player_action_t action; unsigned value; } request_t;
static QueueHandle_t requests;
static SemaphoreHandle_t lock;
static player_state_t published = {.mode = SCANNING, .volume = 35};
// Only the worker accesses the stream, the DAC and the card.
// The UI sees a small snapshot and copies titles under the same mutex.
static player_state_t state;
static library_t library;
static stream_t stream;

static void publish(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    published = state;
    xSemaphoreGive(lock);
}

player_state_t player_snapshot(void)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    player_state_t copy = published;
    xSemaphoreGive(lock);
    return copy;
}

void player_title(unsigned index, char *buffer, size_t size)
{
    if (!size) return;
    buffer[0] = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (index < published.count) {
        const char *name = strrchr(library.path[index], '/') + 1;
        size_t len = strrchr(name, '.') - name;
        if (len >= size) {
            len = size - 1;
            while (len && ((unsigned char)name[len] & 0xc0) == 0x80) --len;
        }
        memcpy(buffer, name, len);
        buffer[len] = 0;
    }
    xSemaphoreGive(lock);
}

bool player_send(player_action_t action, unsigned value)
{
    request_t cmd = {action, value};
    return xQueueSend(requests, &cmd, 0) == pdTRUE;
}

static void close_track(void)
{
    audio_out_stop();
    stream_close(&stream);
}

static void select_track(unsigned index, bool play)
{
    close_track();
    state.index = index;
    state.elapsed = state.duration = state.position = 0;
    const char *path = library.path[index];
    state.mp3 = !strcasecmp(strrchr(path, '.'), ".mp3");
    state.mode = READY;
    if (!play) return;
    ESP_LOGI("player", "Open %s", path);
    esp_err_t err = stream_open(&stream, path);
    if (err == ESP_OK) {
        state.mode = PLAYING;
        state.duration = stream.duration;
    } else {
        ESP_LOGW("player", "Open failed: %s", esp_err_to_name(err));
        state.mode = err == ESP_FAIL ? READ_FAILED : BAD_TRACK;
    }
}

static void scan(void)
{
    close_track();
    state = (player_state_t){.mode = SCANNING, .volume = state.volume, .revision = state.revision + 1};
    publish();  // count == 0 before freeing any strings
    library_clear(&library);
    if (sd_card_remount() != ESP_OK) state.mode = NO_CARD;
    else if (library_scan(&library, SD_ROOT) != ESP_OK) state.mode = READ_FAILED;
    else if (!library.count) state.mode = NO_TRACKS;
    else {
        state.count = library.count;
        select_track(0, false);
    }
}

static void handle(request_t cmd)
{
    if (state.mode == AUDIO_FAILED) return;
    if (cmd.action == CMD_TEST) {
        player_mode_t previous = state.mode;
        state.mode = TESTING;
        publish();
        if (audio_out_test() == ESP_OK) state.mode = previous;
        else {
            close_track();
            state.mode = AUDIO_FAILED;
        }
        return;
    }
    if (cmd.action == CMD_RESCAN) { scan(); return; }
    if (cmd.action == CMD_VOLUME) {
        state.volume = cmd.value > 100 ? 100 : cmd.value;
        return;
    }
    if (!state.count) return;
    switch (cmd.action) {
    case CMD_PLAY_PAUSE:
        if (state.mode == PLAYING) {
            audio_out_stop();
            state.mode = PAUSED;
        } else if (state.mode == PAUSED) {
            state.mode = PLAYING;
        } else select_track(state.index, true);
        break;
    case CMD_PREVIOUS:
        select_track((state.index + state.count - 1) % state.count, true);
        break;
    case CMD_NEXT:
        select_track((state.index + 1) % state.count, true);
        break;
    case CMD_PLAY_INDEX:
        if (cmd.value < state.count) select_track(cmd.value, true);
        break;
    case CMD_SEEK:
        if (stream.file && cmd.value <= 1000) {
            if (cmd.value == 1000) {
                select_track((state.index + 1) % state.count, state.mode == PLAYING);
            } else {
                esp_err_t err = stream_seek(&stream, cmd.value);
                if (err != ESP_OK) {
                    close_track();
                    state.mode = err == ESP_FAIL ? READ_FAILED : BAD_TRACK;
                    break;
                }
                state.position = cmd.value;
                state.elapsed = stream.elapsed;
            }
        }
        break;
    default: break;
    }
}

static void produce(void)
{
    pcm_block_t block;
    esp_err_t err = stream_next(&stream, &block);
    if (err == ESP_ERR_NOT_FOUND && stream.played) {
        select_track((state.index + 1) % state.count, true);
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGW("player", "Read/decode error: %s", esp_err_to_name(err));
        close_track();
        state.mode = err == ESP_FAIL ? READ_FAILED : BAD_TRACK;
        return;
    }
    if (block.frames) {
        if (audio_out_write(block.samples, block.frames, block.channels, block.rate,
                            state.volume) != ESP_OK) {
            close_track();
            state.mode = AUDIO_FAILED;
            return;
        }
    } else {
        // A corrupt file or a long tag must not occupy an entire CPU core.
        vTaskDelay(1);
    }
    state.elapsed = stream.elapsed;
    state.duration = stream.duration;
    state.position = (uint64_t)stream.pos * 1000 / stream.media.bytes;
}

static void worker(void *arg)
{
    scan();
    publish();
    for (;;) {
        request_t cmd;
        TickType_t wait = state.mode == PLAYING ? 0 : portMAX_DELAY;
        if (xQueueReceive(requests, &cmd, wait) == pdTRUE) handle(cmd);
        else produce();
        publish();
    }
}

esp_err_t player_start(bool audio_ready)
{
    lock = xSemaphoreCreateMutex();
    requests = xQueueCreate(12, sizeof(request_t));
    if (!requests || !lock) return ESP_ERR_NO_MEM;
    state = published;
    if (!audio_ready || stream_init() != ESP_OK) {
        state.mode = AUDIO_FAILED;
        publish();
        return ESP_OK;
    }
    return xTaskCreatePinnedToCore(worker, "sd_player", 16384, NULL, 5, NULL, 1)
           == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
