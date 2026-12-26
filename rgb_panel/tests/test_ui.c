#include "player.h"
#include "player_ui.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

asm(".data\n.globl _binary_han16_bin_start\n_binary_han16_bin_start:\n"
    ".incbin \"main/ui/han16.bin\"\n.text\n");

static lv_color_t screen[272][480], strip[480 * 32];
static lv_indev_data_t finger;
static player_state_t state = {
    .mode = PLAYING, .count = 5, .index = 1, .volume = 35,
    .position = 380, .elapsed = 82, .duration = 216, .mp3 = true,
};
static int action = -1;
static unsigned value;
player_state_t player_snapshot(void) { return state; }
bool player_send(player_action_t cmd, unsigned v)
{
    action = cmd;
    value = v;
    return true;
}

void player_title(unsigned i, char *out, size_t n)
{
    const char *names[] = {"河岸边的风", "山间晨雾  Morning Mist", "Blue Distance",
                           "穿过森林的小路", "夜色与星光"};
    snprintf(out, n, "%s", names[i]);
}

static void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *p)
{
    assert(area->x1 >= 0 && area->y1 >= 0 && area->x2 < 480 && area->y2 < 272);
    int w = area->x2 - area->x1 + 1;
    for (int i = area->y1; i <= area->y2; ++i, p += w)
        memcpy(&screen[i][area->x1], p, w * sizeof(*p));
    lv_disp_flush_ready(drv);
}
static void poll_input(lv_indev_drv_t *d, lv_indev_data_t *p) { *p = finger; }
static void step(void)
{
    for (int i = 0; i < 10; ++i) {
        lv_tick_inc(8);
        lv_timer_handler();
    }
}
static int tap(int x, int y)
{
    action = -1;
    finger.point = (lv_point_t){x, y};
    finger.state = LV_INDEV_STATE_PRESSED;
    step();
    finger.state = LV_INDEV_STATE_RELEASED;
    step();
    return action;
}
static void save(const char *path)
{
    player_ui_refresh();
    step();
    lv_refr_now(NULL);
    FILE *f = fopen(path, "wb");
    assert(f && fwrite(screen, sizeof(screen), 1, f) == 1);
    fclose(f);
}

int main(void)
{
    lv_init();
    lv_disp_draw_buf_t buf;
    lv_disp_drv_t disp;
    lv_indev_drv_t ptr;
    lv_disp_draw_buf_init(&buf, strip, NULL, 480 * 32);
    lv_disp_drv_init(&disp);
    disp.hor_res = 480;
    disp.ver_res = 272;
    disp.draw_buf = &buf;
    disp.flush_cb = flush;
    assert(lv_disp_drv_register(&disp));
    lv_indev_drv_init(&ptr);
    ptr.type = LV_INDEV_TYPE_POINTER;
    ptr.read_cb = poll_input;
    assert(lv_indev_drv_register(&ptr));
    player_ui_create(true);
    save("build/host/playing.rgb");
    assert(tap(309, 20) == CMD_TEST);
    assert(tap(320, 191) == CMD_PLAY_PAUSE);
    assert(tap(225, 191) == CMD_PREVIOUS);
    assert(tap(415, 191) == CMD_NEXT);
    assert(tap(235, 246) == CMD_VOLUME && value >= 48 && value <= 53);
    assert(tap(322, 120) == CMD_SEEK && value >= 490 && value <= 510);
    assert(tap(436, 24) == -1);
    save("build/host/library.rgb");
    assert(tap(441, 26) == -1);
    assert(tap(138, 80) == CMD_PLAY_INDEX && value == 4);
    state = (player_state_t){.mode = NO_CARD, .volume = 35};
    save("build/host/no_card.rgb");
    assert(tap(311, 22) == CMD_TEST);
    assert(tap(320, 191) == -1);
    assert(tap(377, 26) == CMD_RESCAN);
    return 0;
}
