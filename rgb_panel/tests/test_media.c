#include "media.h"
#include <assert.h>
#include <string.h>

static bool probe(const void *data, size_t bytes, const char *name, media_info_t *m)
{
    FILE *f = tmpfile();
    assert(f && fwrite(data, 1, bytes, f) == bytes);
    bool ok = media_probe(f, name, m);
    if (ok) assert((uint32_t)ftell(f) == m->start);
    fclose(f);
    return ok;
}

int main(void)
{
    assert(media_supported("a/b.Mp3") && media_supported("a.WaV"));
    assert(!media_supported("bad.wav.bak") && !media_supported("music"));
    media_info_t m;
    uint8_t wav[] = {
        'R','I','F','F',66,0,0,0,'W','A','V','E',
        'J','U','N','K',1,0,0,0,7,0,
        'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,
        'd','a','t','a',12,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        'L','I','S','T',0,0,0,0
    };
    assert(probe(wav, sizeof(wav), "a.WAV", &m));
    assert(!m.mp3 && m.rate == 44100 && m.channels == 2 && m.start == 54 && m.bytes == 12);
    assert(media_offset(&m, 500) == 4 && media_offset(&m, 1000) == 12);
    assert(!probe(wav, 65, "a.wav", &m));
    wav[44] = 24;
    assert(!probe(wav, sizeof(wav), "a.wav", &m));
    wav[44] = 16;
    wav[50] = 11;
    assert(!probe(wav, sizeof(wav), "a.wav", &m));
    wav[50] = 12;
    wav[32] = 1;
    wav[42] = 2;
    assert(probe(wav, sizeof(wav), "a.wav", &m) && m.channels == 1);
    assert(media_offset(&m, 500) == 6);
    uint8_t tags[10 + 130 + 10 + 512 + 128] = {'I','D','3',4,0,16,0,0,1,2};
    memcpy(tags + sizeof(tags) - 128, "TAG", 3);
    assert(probe(tags, sizeof(tags), "test.mp3", &m));
    assert(m.mp3 && m.start == 150 && m.bytes == 512 && media_offset(&m, 500) == 256);
    assert(!probe(tags, 149, "test.mp3", &m));
    tags[6] = 0x80;
    assert(!probe(tags, sizeof(tags), "test.mp3", &m));
    // Synthetic MPEG-1 header bytes only. 128 kb/s -> 417 bytes at 44.1 kHz.
    uint8_t window[600] = {0xff, 0xfb, 0x90};
    memcpy(window + 11, (uint8_t[]){0xff,0xfb,0x90}, 3);
    memcpy(window + 428, (uint8_t[]){0xff,0xfb,0xb0}, 3);
    size_t skip;
    assert(media_mp3_sync(window, sizeof(window), &skip) && skip == 11);
    assert(media_bitrate_duration(12462160, 320) == 312);
    assert(media_bitrate_duration(12462160, 320000) == 312);
    assert(media_bitrate_duration(12462160, 0) == 0);
    assert(media_mp3_duration(window, sizeof(window), 1600011) == 100);
    memcpy(window + 11 + 36, "Xing", 4);
    window[11+43] = 1;
    window[11+46] = 0x27;
    window[11+47] = 0x10;
    assert(media_mp3_duration(window, sizeof(window), 1600011) == 261);
    assert(media_mp3_duration(window, 18, 1600011) == 0);
    assert(!media_mp3_sync(window, 397, &skip));
    window[430] = 0x94;
    assert(!media_mp3_sync(window, sizeof(window), &skip));
    puts("WAV chunk, ID3 metadata, bounds and seek tests passed.");
    return 0;
}
