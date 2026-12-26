#include "board.h"
#include "display.h"
#include "touch.h"
#include "audio_out.h"
#include "player.h"
#include "player_ui.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP
#error "ATK RGB requires native RGB565"
#endif

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(display_write(area->x1, area->y1, area->x2 + 1,
                                                area->y2 + 1, pixels));
    lv_disp_flush_ready(driver);
}

static void read_pointer(lv_indev_drv_t *driver, lv_indev_data_t *data)
{
    static uint16_t x, y;
    data->state = touch_read(&x, &y) ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point.x = x;
    data->point.y = y;
}

static void tick(void *arg) { lv_tick_inc(2); }

static void lvgl_port_init(bool touch_ready)
{
    static lv_disp_draw_buf_t draw;
    static lv_disp_drv_t disp;
    static lv_indev_drv_t pointer;
    lv_init();
    size_t count = LCD_WIDTH * 32;
    lv_color_t *buf = heap_caps_malloc(count * sizeof(*buf), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(buf ? ESP_OK : ESP_ERR_NO_MEM);
    lv_disp_draw_buf_init(&draw, buf, NULL, count);
    lv_disp_drv_init(&disp);
    disp.hor_res = LCD_WIDTH;
    disp.ver_res = LCD_HEIGHT;
    disp.draw_buf = &draw;
    disp.flush_cb = flush;
    ESP_ERROR_CHECK(lv_disp_drv_register(&disp) ? ESP_OK : ESP_ERR_NO_MEM);
    if (touch_ready) {
        lv_indev_drv_init(&pointer);
        pointer.type = LV_INDEV_TYPE_POINTER;
        pointer.read_cb = read_pointer;
        ESP_ERROR_CHECK(lv_indev_drv_register(&pointer) ? ESP_OK : ESP_ERR_NO_MEM);
    }
    const esp_timer_create_args_t timer_cfg = {.callback = tick, .name = "lv_tick"};
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&timer_cfg, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, 2000));
}

void app_main(void)
{
    ESP_ERROR_CHECK(board_init());
    bool audio_ready = audio_out_init() == ESP_OK;
    // If the DAC cannot release ASDOUT, leave GPIO14 unconnected.
    ESP_ERROR_CHECK(display_init(audio_ready));
    if (audio_ready) ESP_ERROR_CHECK_WITHOUT_ABORT(audio_out_check_bus());
    bool touch_ready = touch_init() == ESP_OK;
    lvgl_port_init(touch_ready);
    ESP_ERROR_CHECK(player_start(audio_ready));
    player_ui_create(touch_ready);
    lv_refr_now(NULL);
    ESP_ERROR_CHECK(board_backlight(true));
    ESP_LOGI("player", "UI ready 480x272, touch=%d audio=%d", touch_ready, audio_ready);

    // LVGL is confined to this task. Its UI never blocks on SD or audio I/O.
    int64_t next_refresh = 0;
    while (true) {
        int64_t now = esp_timer_get_time();
        if (now >= next_refresh) {
            player_ui_refresh();
            next_refresh = now + 100000;
        }
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(5) + 1);
    }
}
