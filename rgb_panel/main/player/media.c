#include "media.h"
#include <string.h>
#include <strings.h>

static uint32_t u16(const uint8_t *b) { return b[0] | (b[1] << 8); }
static uint32_t u32(const uint8_t *b) { return u16(b) | (u16(b+2) << 16); }

bool media_supported(const char *path)
{
    const char *ext = strrchr(path, '.');
    return ext && (!strcasecmp(ext, ".wav") || !strcasecmp(ext, ".mp3"));
}

static bool wav_probe(FILE *f, uint32_t size, media_info_t *m)
{
    uint8_t buf[16];
    if (fread(buf, 1, 12, f) != 12 || memcmp(buf, "RIFF", 4) || memcmp(buf+8, "WAVE", 4))
        return false;
    // Walk RIFF chunks rather than assuming a 44-byte WAV header.
    uint32_t pos = 12;
    for (unsigned i = 0; i < 256 && size - pos >= 8; ++i) {
        if (fseek(f, pos, SEEK_SET) || fread(buf, 1, 8, f) != 8) return false;
        pos += 8;
        uint32_t len = u32(buf+4);
        if (len > size - pos) return false;
        if (!memcmp(buf, "fmt ", 4)) {
            if (len < 16 || fread(buf, 1, 16, f) != 16) return false;
            m->channels = u16(buf+2);
            m->rate = u32(buf+4);
            if (u16(buf) != 1 || u16(buf+14) != 16 ||
                (m->channels != 1 && m->channels != 2) ||
                u16(buf+12) != 2 * m->channels || m->rate < 8000 || m->rate > 48000)
                return false;
        } else if (!memcmp(buf, "data", 4) && m->channels) {
            m->start = pos;
            m->bytes = len;
            return len && len % (2 * m->channels) == 0;
        }
        if (len + (len & 1) > size - pos) return false;
        pos += len + (len & 1);
    }
    return false;
}

bool media_probe(FILE *file, const char *path, media_info_t *info)
{
    *info = (media_info_t){0};
    if (!media_supported(path) || fseek(file, 0, SEEK_END)) return false;
    long size = ftell(file);
    if (size < 12 || size > 0x7fffffffL || fseek(file, 0, SEEK_SET)) return false;
    if (!strcasecmp(strrchr(path, '.'), ".wav")) return wav_probe(file, size, info);

    // Skip ID3v2 artwork without loading it into RAM. The MP3 parser finds sync.
    uint8_t tag[10];
    if (fread(tag, 1, 10, file) != 10) return false;
    if (!memcmp(tag, "ID3", 3)) {
        uint32_t payload = 0;
        for (int i = 6; i < 10; ++i) {
            if (tag[i] & 0x80) return false;
            payload = (payload << 7) | tag[i];
        }
        info->start = 10 + payload + ((tag[3] == 4 && (tag[5] & 16)) ? 10 : 0);
    }
    if (size >= 128 && !fseek(file, size - 128, SEEK_SET) &&
        fread(tag, 1, 3, file) == 3 && !memcmp(tag, "TAG", 3)) size -= 128;
    if (info->start + 4 > (uint32_t)size || fseek(file, info->start, SEEK_SET)) return false;
    info->mp3 = true;
    info->bytes = size - info->start;
    return true;
}

uint32_t media_offset(const media_info_t *info, unsigned permille)
{
    if (permille >= 1000) return info->bytes;
    uint32_t offset = (uint64_t)info->bytes * permille / 1000;
    return info->mp3 ? offset : offset - offset % (2 * info->channels);
}

static unsigned mp3_header(const uint8_t *b, unsigned *sample_rate, unsigned *kbps)
{
    static const uint16_t mpeg1[] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
    static const uint16_t mpeg2[] = {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};
    static const unsigned rates[] = {44100,48000,32000};
    unsigned ver = (b[1] >> 3) & 3;
    unsigned freq = (b[2] >> 2) & 3;
    unsigned br = b[2] >> 4;
    if (b[0] != 0xff || (b[1] & 0xe6) != 0xe2 || ver == 1 ||
        freq == 3 || !br || br == 15) return 0;
    unsigned rate = rates[freq] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2);
    unsigned bits = ver == 3 ? mpeg1[br] : mpeg2[br];
    if (sample_rate) *sample_rate = rate;
    if (kbps) *kbps = bits;
    return (ver == 3 ? 144000U : 72000U) * bits / rate + ((b[2] >> 1) & 1);
}

bool media_mp3_sync(const uint8_t *buf, size_t len, size_t *skip)
{
    // Confirm a second sync at the expected distance. Its bitrate may differ.
    for (size_t i = 0; i + 4 <= len; ++i) {
        unsigned n = mp3_header(buf + i, NULL, NULL);
        if (!n || i + n > len) continue;
        const uint8_t *next = buf + i + n;
        if (i + n == len || (i + n + 4 <= len && mp3_header(next, NULL, NULL) &&
            !((buf[i+1] ^ next[1]) & 0x18) && !((buf[i+2] ^ next[2]) & 0x0c))) {
            *skip = i;
            return true;
        }
    }
    return false;
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

unsigned media_bitrate_duration(uint32_t bytes, unsigned bitrate)
{
    // Some MP3 decoder builds report kbit/s, others bit/s.
    if (bitrate >= 8 && bitrate <= 640) bitrate *= 1000;
    if (bitrate < 8000 || bitrate > 640000) return 0;
    return ((uint64_t)bytes * 8 + bitrate / 2) / bitrate;
}

unsigned media_mp3_duration(const uint8_t *buf, size_t len, uint32_t bytes)
{
    size_t skip;
    if (!media_mp3_sync(buf, len, &skip) || skip >= bytes) return 0;
    const uint8_t *p = buf + skip;
    unsigned rate = 0, kbps = 0, frames = 0;
    unsigned frame = mp3_header(p, &rate, &kbps);
    bool v1 = ((p[1] >> 3) & 3) == 3;
    bool mono = (p[3] >> 6) == 3;
    unsigned side = v1 ? (mono ? 17 : 32) : (mono ? 9 : 17);
    unsigned off = 4 + side;
    if (frame >= off + 12 && (!memcmp(p + off, "Xing", 4) || !memcmp(p + off, "Info", 4))
        && (be32(p + off + 4) & 1)) {
        frames = be32(p + off + 8);
    } else if (frame >= 54 && !memcmp(p + 36, "VBRI", 4)) {
        frames = be32(p + 50);
    }
    if (frames && frames <= bytes / 24)
        return ((uint64_t)frames * (v1 ? 1152 : 576) + rate / 2) / rate;
    return media_bitrate_duration(bytes - skip, kbps);
}
