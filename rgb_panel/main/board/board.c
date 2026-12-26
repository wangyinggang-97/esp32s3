#include "board.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define XL_ADDR 0x20
#define PA_SHUTDOWN BIT(2)
#define LCD_BL BIT(8)
#define CT_RST BIT(9)

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t xl;
static SemaphoreHandle_t xl_lock;

i2c_master_bus_handle_t board_bus(void) { return bus; }

// XL9555 ports come in pairs. Preserve the camera, keys and other unrelated pins.
static esp_err_t update(uint8_t reg, uint16_t mask, uint16_t bits)
{
    uint8_t bytes[3] = {reg};
    xSemaphoreTake(xl_lock, portMAX_DELAY);
    esp_err_t err = i2c_master_transmit_receive(xl, bytes, 1, bytes + 1, 2, 50);
    if (err == ESP_OK) {
        uint16_t value = ((bytes[1] | (bytes[2] << 8)) & ~mask) | (bits & mask);
        bytes[1] = value;
        bytes[2] = value >> 8;
        err = i2c_master_transmit(xl, bytes, sizeof(bytes), 50);
    }
    xSemaphoreGive(xl_lock);
    return err;
}

esp_err_t board_init(void)
{
    xl_lock = xSemaphoreCreateMutex();
    if (!xl_lock) return ESP_ERR_NO_MEM;
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = BOARD_SDA, .scl_io_num = BOARD_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&cfg, &bus), "board", "I2C0");
    i2c_device_config_t dev = {.device_address = XL_ADDR, .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &dev, &xl), "board", "XL9555");
    const uint16_t outputs = PA_SHUTDOWN | LCD_BL | CT_RST;
    // Set output latches before switching directions. Hold GT911 in reset.
    ESP_RETURN_ON_ERROR(update(2, outputs, PA_SHUTDOWN), "board", "XL9555 output");
    return update(6, outputs, 0);
}

esp_err_t board_backlight(bool on) { return update(2, LCD_BL, on ? LCD_BL : 0); }
esp_err_t board_touch_reset(bool asserted) { return update(2, CT_RST, asserted ? 0 : CT_RST); }
esp_err_t board_speaker(bool on)
{
    ESP_RETURN_ON_ERROR(update(2, PA_SHUTDOWN, on ? 0 : PA_SHUTDOWN), "board", "SPK_EN");
    // Read the physical pin on port 0, not just its output latch.
    uint8_t reg = 0, pins;
    xSemaphoreTake(xl_lock, portMAX_DELAY);
    esp_err_t err = i2c_master_transmit_receive(xl, &reg, 1, &pins, 1, 50);
    xSemaphoreGive(xl_lock);
    ESP_RETURN_ON_ERROR(err, "board", "XL9555 input P0");
    bool shutdown = (pins & PA_SHUTDOWN) != 0;
    ESP_LOGI("board", "XL9555 P0.2=%d, speaker %s", shutdown, shutdown ? "off" : "on");
    ESP_RETURN_ON_FALSE(shutdown == !on, ESP_ERR_INVALID_RESPONSE, "board", "SPK_EN mismatch");
    return ESP_OK;
}
