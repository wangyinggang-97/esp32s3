#include "touch.h"
#include "board.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define TAG "gt911"
static i2c_master_dev_handle_t dev;
static uint16_t range_x, range_y;
static bool swap_xy;

static uint16_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

static esp_err_t reg_read(uint16_t reg, uint8_t *buf, size_t size)
{
    const uint8_t addr[] = {reg >> 8, reg & 255};
    return i2c_master_transmit_receive(dev, addr, 2, buf, size, 25);
}

esp_err_t touch_init(void)
{
    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t config = {
        .i2c_port = I2C_NUM_1, .sda_io_num = TOUCH_SDA, .scl_io_num = TOUCH_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&config, &bus), TAG, "I2C1");
    ESP_RETURN_ON_ERROR(board_touch_reset(true), TAG, "RST low");
    gpio_set_direction(TOUCH_INT, GPIO_MODE_OUTPUT);
    gpio_set_level(TOUCH_INT, 0);  // INT low at reset release selects 0x5D.
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_RETURN_ON_ERROR(board_touch_reset(false), TAG, "RST high");
    vTaskDelay(pdMS_TO_TICKS(60));
    gpio_set_direction(TOUCH_INT, GPIO_MODE_INPUT);
    vTaskDelay(pdMS_TO_TICKS(60));

    uint8_t address = 0x5d;
    if (i2c_master_probe(bus, address, 30) != ESP_OK) address = 0x14;
    ESP_RETURN_ON_ERROR(i2c_master_probe(bus, address, 30), TAG, "No GT911 at 0x5D/0x14");
    const i2c_device_config_t cfg = {.device_address = address, .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &cfg, &dev), TAG, "device");
    uint8_t id[5] = {0}, size[4];
    ESP_RETURN_ON_ERROR(reg_read(0x8140, id, 4), TAG, "ID");
    ESP_RETURN_ON_ERROR(reg_read(0x8048, size, 4), TAG, "geometry");
    range_x = le16(size);
    range_y = le16(size + 2);
    ESP_RETURN_ON_FALSE(id[0] == '9' && range_x >= 2 && range_y >= 2,
                        ESP_ERR_INVALID_RESPONSE, TAG, "bad touch configuration");
    swap_xy = range_x < range_y;
#if CONFIG_PLAYER_TOUCH_TOGGLE_SWAP
    swap_xy = !swap_xy;
#endif
    ESP_LOGI(TAG, "GT%s at 0x%02x: %ux%u, swap=%d", (char *)id, address, range_x, range_y, swap_xy);
    return ESP_OK;
}

static uint16_t scale(uint16_t value, uint16_t range, uint16_t pixels)
{
    return value >= range ? pixels - 1 : (uint32_t)value * pixels / range;
}

bool touch_read(uint16_t *x, uint16_t *y)
{
    static int64_t pressed_at;
    static uint16_t px, py;
    uint8_t data[6];
    if (!dev || reg_read(0x814e, data, sizeof(data)) != ESP_OK) {
        pressed_at = 0;
        return false;
    }
    if (data[0] & 0x80) {
        // Acknowledge only a ready report. An idle poll is not a finger release.
        const uint8_t ack[] = {0x81, 0x4e, 0};
        int points = data[0] & 0xf;
        if (i2c_master_transmit(dev, ack, sizeof(ack), 25) != ESP_OK ||
            !points || points > 5) {
            pressed_at = 0;
            return false;
        }
        uint16_t a = le16(data + 2), b = le16(data + 4);
        px = scale(swap_xy ? b : a, swap_xy ? range_y : range_x, LCD_WIDTH);
        py = scale(swap_xy ? a : b, swap_xy ? range_x : range_y, LCD_HEIGHT);
#if CONFIG_PLAYER_TOUCH_MIRROR_X
        px = LCD_WIDTH - 1 - px;
#endif
#if CONFIG_PLAYER_TOUCH_MIRROR_Y
        py = LCD_HEIGHT - 1 - py;
#endif
        pressed_at = esp_timer_get_time();
    }
    *x = px;
    *y = py;
    return pressed_at && esp_timer_get_time() - pressed_at < 120000;
}
