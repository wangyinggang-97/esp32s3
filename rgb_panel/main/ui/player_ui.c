#include "player_ui.h"
#include "player.h"
#include "lvgl.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(player_font);
#define BG 0x131327
#define TILE 0x333052
#define INK 0xfff8ef
#define SUB 0xb6b6da
#define MINT 0x59ebc2
#define PEACH 0xff996f
#define COLOR lv_color_hex
#define PAGE_SIZE 4

static struct {
    lv_obj_t *title, *state, *format, *time, *length, *counter, *play_icon;
    lv_obj_t *progress, *volume, *level, *library, *page_number;
    lv_obj_t *row[PAGE_SIZE], *name[PAGE_SIZE], *number[PAGE_SIZE];
    lv_obj_t *controls[4], *test;
    unsigned first;
    bool touch, listing, dirty;
    player_state_t last;
} ui;

static void solid(lv_obj_t *obj, unsigned rgb)
{
    lv_obj_set_style_bg_color(obj, COLOR(rgb), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, int radius, unsigned rgb)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_radius(o, radius, 0);
    solid(o, rgb);
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, int x, int y, const lv_font_t *font,
                       unsigned rgb, const char *str)
{
    lv_obj_t *o = lv_label_create(parent);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, COLOR(rgb), 0);
    lv_label_set_text(o, str);
    lv_obj_set_pos(o, x, y);
    return o;
}

static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h,
                        const char *str, unsigned bg, lv_event_cb_t cb, int value)
{
    lv_obj_t *o = box(parent, x, y, w, h, h/2, bg);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, COLOR(0x747092), LV_STATE_PRESSED);
    lv_obj_set_style_opa(o, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_add_event_cb(o, cb, LV_EVENT_CLICKED, (void *)(intptr_t)value);
    if (str) {
        lv_obj_t *icon = label(o, 0, 0, &lv_font_montserrat_22, bg == MINT ? BG : INK, str);
        lv_obj_center(icon);
    }
    return o;
}

static lv_obj_t *slider(lv_obj_t *parent, int x, int y, int w, int maximum, lv_event_cb_t cb)
{
    lv_obj_t *s = lv_slider_create(parent);
    lv_obj_set_size(s, w, 6);
    lv_obj_set_pos(s, x, y);
    lv_slider_set_range(s, 0, maximum);
    lv_obj_set_ext_click_area(s, 14);
    lv_obj_set_style_bg_color(s, COLOR(0x535078), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, COLOR(MINT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, COLOR(INK), LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 5, LV_PART_KNOB);
    lv_obj_add_event_cb(s, cb, LV_EVENT_RELEASED, NULL);
    return s;
}

static void artwork(lv_obj_t *screen)
{
    lv_obj_t *cover = box(screen, 18, 52, 146, 146, 18, 0x7966ee);
    lv_obj_set_style_bg_grad_color(cover, COLOR(0xff876f), 0);
    lv_obj_set_style_bg_grad_dir(cover, LV_GRAD_DIR_VER, 0);
    box(cover, 14, 16, 122, 122, 61, 0x523963);
    box(cover, 12, 12, 122, 122, 61, 0x19162c);
    for (int i = 18; i <= 42; i += 6) {
        int d = 146 - 2*i;
        lv_obj_t *ring = box(cover, i, i, d, d, d/2, 0x19162c);
        lv_obj_set_style_border_width(ring, 1, 0);
        lv_obj_set_style_border_color(ring, COLOR(0x41395a), 0);
    }
    box(cover, 48, 48, 50, 50, 25, PEACH);
    box(cover, 53, 53, 40, 40, 20, MINT);
    box(cover, 68, 68, 10, 10, 5, BG);
    box(cover, 121, 12, 14, 14, 7, INK);
    static const lv_point_t arm[] = {{128,19},{128,65},{103,93}};
    lv_obj_t *line = lv_line_create(cover);
    lv_line_set_points(line, arm, 3);
    lv_obj_set_style_line_color(line, COLOR(INK), 0);
    lv_obj_set_style_line_width(line, 4, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
}

static void action(lv_event_t *e)
{
    player_action_t cmd = (player_action_t)(intptr_t)lv_event_get_user_data(e);
    player_send(cmd, 0);
}

static void slider_released(lv_event_t *e)
{
    lv_obj_t *s = lv_event_get_target(e);
    player_send(s == ui.volume ? CMD_VOLUME : CMD_SEEK, lv_slider_get_value(s));
}

static void show_list(lv_event_t *e)
{
    ui.listing = !ui.listing;
    if (ui.listing) {
        ui.first = ui.last.index / PAGE_SIZE * PAGE_SIZE;
        ui.dirty = true;
        lv_obj_clear_flag(ui.library, LV_OBJ_FLAG_HIDDEN);
        player_ui_refresh();
    } else lv_obj_add_flag(ui.library, LV_OBJ_FLAG_HIDDEN);
}

static void choose(lv_event_t *e)
{
    unsigned index = ui.first + (unsigned)(intptr_t)lv_event_get_user_data(e);
    if (index < ui.last.count && player_send(CMD_PLAY_INDEX, index)) show_list(e);
}

static void page(lv_event_t *e)
{
    int step = (intptr_t)lv_event_get_user_data(e);
    if (step > 0 && ui.first + PAGE_SIZE < ui.last.count) ui.first += PAGE_SIZE;
    if (step < 0 && ui.first >= PAGE_SIZE) ui.first -= PAGE_SIZE;
    ui.dirty = true;
    player_ui_refresh();
}

static void make_library(lv_obj_t *screen)
{
    ui.library = box(screen, 0, 0, 480, 272, 0, BG);
    lv_obj_add_flag(ui.library, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    button(ui.library, 10, 4, 48, 44, LV_SYMBOL_LEFT, TILE, show_list, 0);
    label(ui.library, 72, 14, &player_font, INK, "播放列表");
    ui.page_number = label(ui.library, 216, 16, &lv_font_montserrat_14, SUB, "");
    button(ui.library, 358, 4, 50, 44, LV_SYMBOL_UP, TILE, page, -1);
    button(ui.library, 416, 4, 50, 44, LV_SYMBOL_DOWN, TILE, page, 1);
    for (int i = 0; i < PAGE_SIZE; ++i) {
        lv_obj_t *o = button(ui.library, 12, 55 + 54*i, 456, 48, NULL, TILE, choose, i);
        ui.row[i] = o;
        lv_obj_set_style_radius(o, 10, 0);
        ui.number[i] = label(o, 14, 15, &lv_font_montserrat_14, MINT, "");
        ui.name[i] = label(o, 62, 13, &player_font, INK, "");
        lv_obj_set_size(ui.name[i], 380, 22);
        lv_label_set_long_mode(ui.name[i], LV_LABEL_LONG_DOT);
    }
}

static void update_library(const player_state_t *s)
{
    char title[256];
    if (ui.first >= s->count) ui.first = 0;
    lv_label_set_text_fmt(ui.page_number, "%u / %u", ui.first / PAGE_SIZE + 1,
                          (s->count + PAGE_SIZE - 1) / PAGE_SIZE);
    for (unsigned i = 0; i < PAGE_SIZE; ++i) {
        unsigned track = ui.first + i;
        if (track >= s->count) {
            lv_obj_add_flag(ui.row[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(ui.row[i], LV_OBJ_FLAG_HIDDEN);
        solid(ui.row[i], track == s->index ? 0x4f497b : TILE);
        lv_label_set_text_fmt(ui.number[i], "%03u", track + 1);
        player_title(track, title, sizeof(title));
        lv_label_set_text(ui.name[i], title);
    }
    ui.dirty = false;
}

void player_ui_create(bool touch_ready)
{
    ui.touch = touch_ready;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    solid(screen, BG);
    for (int i = 0; i < 5; ++i) {
        int h = (int[]){9,17,24,14,8}[i];
        box(screen, 19 + 5*i, 24 - h/2, 3, h, 2, MINT);
    }
    label(screen, 55, 12, &player_font, INK, "随身听");
    ui.counter = label(screen, 184, 15, &lv_font_montserrat_14, SUB, "");
    ui.test = button(screen, 278, 2, 66, 44, NULL, TILE, action, CMD_TEST);
    lv_obj_center(label(ui.test, 0, 0, &player_font, MINT, "试音"));
    button(screen, 353, 2, 50, 44, LV_SYMBOL_REFRESH, TILE, action, CMD_RESCAN);
    ui.controls[0] = button(screen, 413, 2, 50, 44, LV_SYMBOL_LIST, TILE, show_list, 0);
    artwork(screen);
    ui.format = label(screen, 18, 205, &lv_font_montserrat_14, SUB, "");
    lv_obj_set_width(ui.format, 146);
    lv_obj_set_style_text_align(ui.format, LV_TEXT_ALIGN_CENTER, 0);
    ui.state = label(screen, 184, 51, &player_font, MINT, "");
    ui.title = label(screen, 184, 81, &player_font, INK, "");
    lv_obj_set_width(ui.title, 276);
    lv_label_set_long_mode(ui.title, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_anim_speed(ui.title, 35, 0);
    ui.progress = slider(screen, 190, 119, 263, 1000, slider_released);
    ui.time = label(screen, 184, 135, &lv_font_montserrat_14, SUB, "");
    ui.length = label(screen, 372, 135, &lv_font_montserrat_14, SUB, "");
    lv_obj_set_width(ui.length, 88);
    lv_obj_set_style_text_align(ui.length, LV_TEXT_ALIGN_RIGHT, 0);
    ui.controls[1] = button(screen, 202, 168, 52, 48, LV_SYMBOL_PREV, TILE, action, CMD_PREVIOUS);
    ui.controls[2] = button(screen, 286, 158, 72, 66, NULL, MINT, action, CMD_PLAY_PAUSE);
    ui.play_icon = label(ui.controls[2], 0, 0, &lv_font_montserrat_28, BG, LV_SYMBOL_PLAY);
    lv_obj_center(ui.play_icon);
    ui.controls[3] = button(screen, 390, 168, 52, 48, LV_SYMBOL_NEXT, TILE, action, CMD_NEXT);
    label(screen, 19, 237, &lv_font_montserrat_18, INK, LV_SYMBOL_VOLUME_MAX);
    ui.volume = slider(screen, 66, 245, 334, 100, slider_released);
    ui.level = label(screen, 424, 239, &lv_font_montserrat_14, INK, "");
    make_library(screen);
    ui.last.mode = NO_CARD;
    ui.last.revision = UINT32_MAX;
    player_ui_refresh();
}

static void clock_label(lv_obj_t *label_obj, unsigned seconds)
{
    lv_label_set_text_fmt(label_obj, "%02u:%02u", seconds/60, seconds%60);
}

void player_ui_refresh(void)
{
    static const char *const status[] = {
        [SCANNING] = "正在读取 SD 卡", [NO_CARD] = "未能挂载 SD 卡",
        [NO_TRACKS] = "没有找到歌曲", [READY] = "准备就绪", [PLAYING] = "正在播放",
        [PAUSED] = "已暂停", [BAD_TRACK] = "无法解码，可切换下一首",
        [READ_FAILED] = "读卡失败，请重新扫描", [AUDIO_FAILED] = "音频设备异常",
        [TESTING] = "喇叭试音中",
    };
    player_state_t s = player_snapshot();
    bool fresh = s.revision != ui.last.revision || s.index != ui.last.index ||
                 s.count != ui.last.count || s.mode != ui.last.mode;
    if (fresh) {
        char title[256] = {0};
        if (s.count) player_title(s.index, title, sizeof(title));
        else if (s.mode == AUDIO_FAILED) strcpy(title, "请检查 ES8388 和 I2S");
        else if (s.mode == NO_TRACKS) strcpy(title, "请添加 MP3 或 WAV 文件");
        else if (s.mode != SCANNING) strcpy(title, "插入 FAT32 卡后点右上角刷新");
        lv_label_set_text(ui.title, title);
        lv_label_set_text(ui.state, ui.touch ? status[s.mode] : "触摸异常，请检查 GT911");
        lv_label_set_text(ui.play_icon, s.mode == PLAYING ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
        lv_obj_center(ui.play_icon);
        lv_label_set_text(ui.format, !s.count ? "SD CARD" : s.mp3 ? "MP3" : "WAV  /  PCM");
        lv_label_set_text_fmt(ui.counter, "%03u  /  %03u", s.count ? s.index+1 : 0, s.count);
        if (s.mode == TESTING || s.mode == SCANNING || s.mode == AUDIO_FAILED)
            lv_obj_add_state(ui.test, LV_STATE_DISABLED);
        else lv_obj_clear_state(ui.test, LV_STATE_DISABLED);
        for (int i = 0; i < 4; i++) {
            if (s.count && s.mode != AUDIO_FAILED && s.mode != TESTING) lv_obj_clear_state(ui.controls[i], LV_STATE_DISABLED);
            else lv_obj_add_state(ui.controls[i], LV_STATE_DISABLED);
        }
        if (s.mode == PLAYING || s.mode == PAUSED) lv_obj_add_flag(ui.progress, LV_OBJ_FLAG_CLICKABLE);
        else lv_obj_clear_flag(ui.progress, LV_OBJ_FLAG_CLICKABLE);
    }
    if (!lv_slider_is_dragged(ui.progress))
        lv_slider_set_value(ui.progress, s.position, LV_ANIM_OFF);
    if (fresh || s.elapsed != ui.last.elapsed) clock_label(ui.time, s.elapsed);
    if (fresh || s.duration != ui.last.duration) {
        if (s.duration) clock_label(ui.length, s.duration);
        else lv_label_set_text(ui.length, "--:--");
    }
    if (!lv_slider_is_dragged(ui.volume)) lv_slider_set_value(ui.volume, s.volume, LV_ANIM_OFF);
    unsigned vol = lv_slider_get_value(ui.volume);
    if (fresh || s.volume != ui.last.volume || lv_slider_is_dragged(ui.volume))
        lv_label_set_text_fmt(ui.level, "%u%%", vol);
    if (ui.listing && (fresh || ui.dirty)) update_library(&s);
    ui.last = s;
}
