// Han16 bitmap subset, see OFL-1.1.txt. Keep the LVGL Latin and symbol glyphs.
#include "lvgl.h"

extern const uint8_t han16[] asm("_binary_han16_bin_start");

static const uint8_t *bitmap(const lv_font_t *font, uint32_t c)
{
    if (c >= 0x4e00 && c < 0xa000) return han16 + (c - 0x4e00) * 32;
    if (c >= 0x3000 && c < 0x3040) return han16 + (0x5200 + c - 0x3000) * 32;
    if (c >= 0xff01 && c < 0xff61) return han16 + (0x5240 + c - 0xff01) * 32;
    return NULL;
}

static bool describe(const lv_font_t *font, lv_font_glyph_dsc_t *d, uint32_t c, uint32_t next)
{
    if (!bitmap(font, c)) return false;
    *d = (lv_font_glyph_dsc_t){.adv_w = 17, .box_w = 16, .box_h = 16, .ofs_y = -2, .bpp = 1};
    return true;
}

const lv_font_t player_font = {
    .get_glyph_dsc = describe, .get_glyph_bitmap = bitmap,
    .line_height = 22, .base_line = 5, .fallback = &lv_font_montserrat_18,
};
