#include "display.h"
#include "board.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_check.h"

static esp_lcd_panel_handle_t panel;
enum { BOUNCE_LINES = 8 };
_Static_assert(LCD_HEIGHT % BOUNCE_LINES == 0, "RGB bounce buffer must divide a frame");

esp_err_t display_init(bool red_msb_available)
{
    esp_lcd_rgb_panel_config_t config = {
        .data_width = 16, .dma_burst_size = 64, .num_fbs = 1,
        .bounce_buffer_size_px = LCD_WIDTH * BOUNCE_LINES,
        .clk_src = LCD_CLK_SRC_DEFAULT, .disp_gpio_num = -1,
        .hsync_gpio_num = -1, .vsync_gpio_num = -1,
        .de_gpio_num = LCD_DE, .pclk_gpio_num = LCD_PCLK,
        .data_gpio_nums = LCD_DATA_PINS,
        .timings = {
            .pclk_hz = LCD_CLOCK_HZ, .h_res = LCD_WIDTH, .v_res = LCD_HEIGHT,
            .hsync_back_porch = 40, .hsync_front_porch = 20, .hsync_pulse_width = 1,
            .vsync_back_porch = 8, .vsync_front_porch = 4, .vsync_pulse_width = 1,
            .flags.pclk_active_neg = true,
        },
        .flags.fb_in_psram = true,
    };
    if (!red_msb_available) config.data_gpio_nums[15] = GPIO_NUM_NC;
    ESP_RETURN_ON_ERROR(esp_lcd_new_rgb_panel(&config, &panel), "display", "RGB");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), "display", "reset");
    return esp_lcd_panel_init(panel);
}

esp_err_t display_write(int x1, int y1, int x2, int y2, const void *rgb565)
{
    return esp_lcd_panel_draw_bitmap(panel, x1, y1, x2, y2, rgb565);
}
