#include "stream.h"
#include "esp_mp3_dec.h"
#include "esp_audio_simple_dec.h"
#include "esp_log.h"

esp_err_t stream_init(void)
{
    return esp_mp3_dec_register() == ESP_AUDIO_ERR_OK ? ESP_OK : ESP_FAIL;
}

void stream_close(stream_t *s)
{
    if (s->decoder) esp_audio_simple_dec_close(s->decoder);
    if (s->file) fclose(s->file);
    s->decoder = NULL;
    s->file = NULL;
}

esp_err_t stream_open(stream_t *s, const char *path)
{
    s->pos = s->used = s->available = s->played = 0;
    s->duration = s->elapsed = 0;
    s->file = fopen(path, "rb");
    if (!s->file) return ESP_FAIL;
    if (!media_probe(s->file, path, &s->media)) {
        stream_close(s);
        return ESP_ERR_INVALID_RESPONSE;
    }
    if (s->media.mp3) {
        size_t n = s->media.bytes < sizeof(s->input) ? s->media.bytes : sizeof(s->input);
        if (fread(s->input, 1, n, s->file) != n) {
            stream_close(s);
            return ESP_FAIL;
        }
        s->available = n;
        s->duration = media_mp3_duration(s->input, n, s->media.bytes);
        ESP_LOGI("stream", "MP3 payload=%lu bytes, duration=%lu s",
                 (unsigned long)s->media.bytes, (unsigned long)s->duration);
        esp_audio_simple_dec_cfg_t cfg = {.dec_type = ESP_AUDIO_SIMPLE_DEC_TYPE_MP3};
        if (esp_audio_simple_dec_open(&cfg, &s->decoder) != ESP_AUDIO_ERR_OK) {
            stream_close(s);
            return ESP_ERR_NOT_SUPPORTED;
        }
    } else {
        s->duration = s->media.bytes / (s->media.rate * s->media.channels * 2);
    }
    return ESP_OK;
}

esp_err_t stream_seek(stream_t *s, unsigned permille)
{
    uint32_t target = media_offset(&s->media, permille);
    if (s->decoder) {
        // Start a new parser on a frame boundary. A reset of a non-frame
        // decoder is only specified for playback from the start of the file.
        if (target && s->media.bytes > sizeof(s->input)) {
            if (target > s->media.bytes - sizeof(s->input))
                target = s->media.bytes - sizeof(s->input);
            if (fseek(s->file, s->media.start + target, SEEK_SET) ||
                fread(s->input, 1, sizeof(s->input), s->file) != sizeof(s->input)) return ESP_FAIL;
            size_t skip;
            if (media_mp3_sync(s->input, sizeof(s->input), &skip)) target += skip;
        } else target = 0;
        esp_audio_simple_dec_close(s->decoder);
        s->decoder = NULL;
        esp_audio_simple_dec_cfg_t cfg = {.dec_type = ESP_AUDIO_SIMPLE_DEC_TYPE_MP3};
        if (esp_audio_simple_dec_open(&cfg, &s->decoder) != ESP_AUDIO_ERR_OK)
            return ESP_ERR_NOT_SUPPORTED;
    }
    if (fseek(s->file, s->media.start + target, SEEK_SET)) return ESP_FAIL;
    s->pos = target;
    s->available = s->used = 0;
    s->played = s->media.mp3 ? (uint64_t)s->duration * s->media.rate * permille / 1000
                              : target / (2 * s->media.channels);
    s->elapsed = s->media.rate ? s->played / s->media.rate : 0;
    return ESP_OK;
}

static esp_err_t mp3_next(stream_t *s, size_t *decoded)
{
    if (!s->available) {
        uint32_t count = s->media.bytes - s->pos;
        if (count > sizeof(s->input)) count = sizeof(s->input);
        if (fread(s->input, 1, count, s->file) != count) return ESP_FAIL;
        s->used = 0;
        s->available = count;
    }
    esp_audio_simple_dec_raw_t raw = {
        .buffer = s->input + s->used, .len = s->available,
        .eos = s->pos + s->available == s->media.bytes,
    };
    esp_audio_simple_dec_out_t block = {.buffer = (uint8_t *)s->pcm, .len = sizeof(s->pcm)};
    esp_audio_err_t ret = esp_audio_simple_dec_process(s->decoder, &raw, &block);
    if (ret != ESP_AUDIO_ERR_OK || raw.consumed > s->available ||
        (!raw.consumed && !block.decoded_size)) {
        ESP_LOGW("stream", "MP3 decode failed (%d) at %lu", ret, (unsigned long)s->pos);
        return ESP_ERR_INVALID_RESPONSE;
    }
    s->used += raw.consumed;
    s->pos += raw.consumed;
    s->available -= raw.consumed;
    *decoded = block.decoded_size;
    if (!*decoded) return ESP_OK;

    esp_audio_simple_dec_info_t info = {0};
    if (esp_audio_simple_dec_get_info(s->decoder, &info) != ESP_AUDIO_ERR_OK ||
        info.bits_per_sample != 16 || info.channel < 1 || info.channel > 2 ||
        info.sample_rate < 8000 || info.sample_rate > 48000 || *decoded > sizeof(s->pcm))
        return ESP_ERR_NOT_SUPPORTED;
    if (!s->media.rate) ESP_LOGI("stream", "MP3 decoder bitrate field=%lu", (unsigned long)info.bitrate);
    s->media.rate = info.sample_rate;
    s->media.channels = info.channel;
    // The byte-time relationship is approximate for VBR.
    if (!s->duration && info.bitrate)
        s->duration = media_bitrate_duration(s->media.bytes, info.bitrate);
    return ESP_OK;
}

esp_err_t stream_next(stream_t *s, pcm_block_t *out)
{
    *out = (pcm_block_t){0};
    if (s->pos >= s->media.bytes) return ESP_ERR_NOT_FOUND;
    size_t bytes = 0;
    if (s->media.mp3) {
        esp_err_t ret = mp3_next(s, &bytes);
        if (ret != ESP_OK || !bytes) return ret;
    } else {
        bytes = s->media.bytes - s->pos;
        if (bytes > 2048) bytes = 2048;
        if (fread(s->pcm, 1, bytes, s->file) != bytes) return ESP_FAIL;
        s->pos += bytes;
    }
    if (bytes % (2 * s->media.channels)) return ESP_ERR_INVALID_RESPONSE;
    out->samples = s->pcm;
    out->channels = s->media.channels;
    out->rate = s->media.rate;
    out->frames = bytes / (2 * out->channels);
    s->played += out->frames;
    s->elapsed = s->played / out->rate;
    return ESP_OK;
}
