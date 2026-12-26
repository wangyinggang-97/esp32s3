#include "audio_out.h"
#include "board.h"
#include "driver/i2s_std.h"
#include "driver/pulse_cnt.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TAG "audio"
#define DMA_FRAMES 192
#define DMA_COUNT 6

static i2c_master_dev_handle_t dac;
static i2s_chan_handle_t tx;
static unsigned active_rate;
static int16_t stereo[DMA_FRAMES * 2];
static unsigned peak, measured_frames, report_after, previous_volume;

static esp_err_t reg_write(uint8_t reg, uint8_t value)
{
    const uint8_t bytes[] = {reg, value};
    return i2c_master_transmit(dac, bytes, sizeof(bytes), 50);
}

static esp_err_t verify(uint8_t reg, uint8_t mask, uint8_t expected)
{
    uint8_t value;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(dac, &reg, 1, &value, 1, 50),
                        TAG, "read ES8388 0x%02x", reg);
    ESP_RETURN_ON_FALSE((value & mask) == expected, ESP_ERR_INVALID_RESPONSE, TAG,
                        "ES8388 0x%02x=0x%02x, expected 0x%02x (mask 0x%02x)",
                        reg, value, expected, mask);
    return ESP_OK;
}

esp_err_t audio_out_init(void)
{
    // CE is low on U7. Use the 7-bit device address, not the 0x20 write byte.
    const i2c_device_config_t dev = {.device_address = 0x10, .scl_speed_hz = 100000};
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(board_bus(), &dev, &dac), TAG, "ES8388");
    ESP_RETURN_ON_ERROR(board_speaker(false), TAG, "PA shutdown");
    ESP_RETURN_ON_ERROR(reg_write(0x00, 0x80), TAG, "reset");
    ESP_RETURN_ON_ERROR(reg_write(0x00, 0x00), TAG, "release reset");
    vTaskDelay(pdMS_TO_TICKS(100));
    // Follow the ATK-DNESP32S3 power-up order. CTRL1.EnRef must stay high.
    const uint8_t init[][2] = {
        {0x0b,0x06},                // ASDOUT high impedance for LCD R7
        {0x19,0x04}, {0x01,0x58}, {0x01,0x50}, {0x02,0xf3}, {0x02,0xf0},
        {0x03,0x09}, {0x00,0x06},   // enable reference and VMID, separate DAC clock
        {0x04,0x00}, {0x08,0x00}, {0x2b,0x80}, // outputs off, slave, shared LRCK
        {0x09,0x88}, {0x0c,0x4c}, {0x0d,0x02}, {0x10,0x00}, {0x11,0x00},
        {0x17,0x18}, {0x18,0x02},   // Philips I2S 16 bits, MCLK = 256 Fs
        {0x1a,0x00}, {0x1b,0x00},   // digital unity
        {0x26,0x00}, {0x27,0xb8}, {0x2a,0xb8}, {0x2d,0x00},
        {0x2e,0x12}, {0x2f,0x12},   // headphone pair at lower gain than OUT2
    };
    for (size_t i = 0; i < sizeof(init) / sizeof(init[0]); ++i) {
        ESP_RETURN_ON_ERROR(reg_write(init[i][0], init[i][1]), TAG, "ES8388 reg %02x", init[i][0]);
    }
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_RETURN_ON_ERROR(reg_write(0x02, 0x00), TAG, "DAC on");
    ESP_RETURN_ON_ERROR(reg_write(0x04, 0x3c), TAG, "OUT1 + OUT2");
    ESP_RETURN_ON_ERROR(reg_write(0x30, 0x19), TAG, "LOUT2");
    ESP_RETURN_ON_ERROR(reg_write(0x31, 0x19), TAG, "ROUT2");
    ESP_RETURN_ON_ERROR(verify(0x0b, 4, 4), TAG, "TRI");
    ESP_RETURN_ON_ERROR(verify(0x00, 0x3f, 0x06), TAG, "reference");
    ESP_RETURN_ON_ERROR(verify(0x02, 0xff, 0x00), TAG, "DAC power");
    ESP_RETURN_ON_ERROR(verify(0x04, 0xfc, 0x3c), TAG, "DAC outputs");
    ESP_RETURN_ON_ERROR(verify(0x27, 0xc0, 0x80), TAG, "left mixer");
    ESP_RETURN_ON_ERROR(verify(0x2a, 0xc0, 0x80), TAG, "right mixer");
    ESP_RETURN_ON_ERROR(verify(0x30, 0x3f, 0x19), TAG, "left volume");
    ESP_RETURN_ON_ERROR(verify(0x31, 0x3f, 0x19), TAG, "right volume");
    ESP_LOGI(TAG, "ES8388 verified: OUT1+OUT2, 16-bit PCM, 64 BCLK/frame, TRI=1");

    i2s_chan_config_t cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    cfg.dma_desc_num = DMA_COUNT;
    cfg.dma_frame_num = DMA_FRAMES;
    cfg.auto_clear = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&cfg, &tx, NULL), TAG, "TX");
    i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = AUDIO_MCLK, .bclk = AUDIO_BCLK, .ws = AUDIO_WS,
                     .dout = AUDIO_DOUT, .din = I2S_GPIO_UNUSED},
    };
    // Keep the DMA payload at 16 bits. The peripheral pads each channel
    // to 32 clocks, with LRCK high for 32 of the 64 clocks in each frame.
    std.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_32BIT;
    std.slot_cfg.ws_width = 32;
    return i2s_channel_init_std_mode(tx, &std);
}

static esp_err_t send_frames(size_t frames)
{
    size_t sent = 0, bytes = frames * 2 * sizeof(int16_t);
    esp_err_t err = i2s_channel_write(tx, stereo, bytes, &sent, 250);
    if (err != ESP_OK) return err;
    return sent == bytes ? ESP_OK : ESP_FAIL;
}

// Count rising edges through the GPIO input matrix while I2S drives each pad.
static unsigned edge_rate(gpio_num_t pin)
{
    pcnt_unit_handle_t unit = NULL;
    pcnt_channel_handle_t channel = NULL;
    pcnt_unit_config_t cfg = {.high_limit = 32767, .low_limit = -32768};
    pcnt_chan_config_t chan = {.edge_gpio_num = pin, .level_gpio_num = -1};
    if (pcnt_new_unit(&cfg, &unit) != ESP_OK) return 0;
    unsigned hz = 0;
    if (pcnt_new_channel(unit, &chan, &channel) == ESP_OK) {
        if (pcnt_channel_set_edge_action(channel, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                         PCNT_CHANNEL_EDGE_ACTION_HOLD) == ESP_OK &&
            pcnt_unit_enable(unit) == ESP_OK) {
            pcnt_unit_clear_count(unit);
            int count = 0;
            int64_t start = esp_timer_get_time();
            if (pcnt_unit_start(unit) == ESP_OK) {
                esp_rom_delay_us(1500);
                pcnt_unit_stop(unit);
                int64_t dt = esp_timer_get_time() - start;
                if (pcnt_unit_get_count(unit, &count) == ESP_OK && dt > 0 && count > 0)
                    hz = 1000000ULL * count / dt;
            }
            pcnt_unit_disable(unit);
        }
        pcnt_del_channel(channel);
    }
    pcnt_del_unit(unit);
    return hz;
}

esp_err_t audio_out_check_bus(void)
{
    // LCD is already configured. Keep the DAC muted and the PA in shutdown.
    ESP_RETURN_ON_ERROR(verify(0x19, 4, 4), TAG, "mute check");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), TAG, "clock check");
    for (int i = 0; i < DMA_FRAMES; ++i) {
        stereo[2*i] = stereo[2*i+1] = (i & 1) ? -1 : 1;
    }
    esp_err_t err = ESP_OK;
    for (int n = 0; n < DMA_COUNT + 2 && err == ESP_OK; ++n) err = send_frames(DMA_FRAMES);
    unsigned mclk = edge_rate(AUDIO_MCLK), bclk = edge_rate(AUDIO_BCLK);
    unsigned lrck = edge_rate(AUDIO_WS), data = edge_rate(AUDIO_DOUT);
    ESP_LOGI(TAG, "I2S edges/s MCLK=%u BCLK=%u LRCK=%u DOUT=%u (muted)",
             mclk, bclk, lrck, data);
    if (mclk < 10500000 || mclk > 12000000 || bclk < 2600000 || bclk > 3050000 ||
        lrck < 40000 || lrck > 48000 || !data)
        ESP_LOGW(TAG, "Check RGB/I2S routing and clock dividers");
    memset(stereo, 0, sizeof(stereo));
    for (int n = 0; n <= DMA_COUNT && err == ESP_OK; ++n) err = send_frames(DMA_FRAMES);
    ESP_RETURN_ON_ERROR(i2s_channel_disable(tx), TAG, "clock check stop");
    return err;
}

void audio_out_stop(void)
{
    if (!active_rate) return;
    // Push silence through the ring to drain the last samples before muting.
    memset(stereo, 0, sizeof(stereo));
    for (int i = 0; i <= DMA_COUNT; ++i) {
        if (send_frames(DMA_FRAMES) != ESP_OK) break;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(board_speaker(false));
    ESP_ERROR_CHECK_WITHOUT_ABORT(reg_write(0x19, 0x04));
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2s_channel_disable(tx));
    active_rate = 0;
}

esp_err_t audio_out_write(const int16_t *pcm, size_t frames, unsigned channels,
                          unsigned rate, unsigned volume)
{
    if (rate < 8000 || rate > 48000 || (channels != 1 && channels != 2) || volume > 100)
        return ESP_ERR_INVALID_ARG;
    if (rate != active_rate) {
        audio_out_stop();
        ESP_LOGI(TAG, "I2S %u Hz, %u ch -> mono speaker", rate, channels);
        const i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);
        ESP_RETURN_ON_ERROR(i2s_channel_reconfig_std_clock(tx, &clk), TAG, "sample rate");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(tx), TAG, "start");
        active_rate = rate;
        peak = measured_frames = 0;
        report_after = rate / 2;
        previous_volume = volume;
        // Restart the codec state machines only after MCLK and LRCK run
        // at the new rate. Keep the amplifier off until the DAC is ready.
        ESP_RETURN_ON_ERROR(reg_write(0x02, 0xf0), TAG, "DAC sync");
        vTaskDelay(pdMS_TO_TICKS(5));
        ESP_RETURN_ON_ERROR(reg_write(0x02, 0), TAG, "DAC restart");
        vTaskDelay(pdMS_TO_TICKS(25));
        ESP_RETURN_ON_ERROR(reg_write(0x19, 0x22), TAG, "unmute");
        ESP_RETURN_ON_ERROR(verify(0x19, 4, 0), TAG, "DAC still muted");
        ESP_RETURN_ON_ERROR(board_speaker(true), TAG, "PA");
    }
    // Both analog channels are summed on the board. Average before scaling.
    if (previous_volume != volume) {
        peak = measured_frames = 0;
        previous_volume = volume;
        report_after = rate / 2;
    }
    const int32_t gain = volume * volume;
    while (frames) {
        size_t n = frames > DMA_FRAMES ? DMA_FRAMES : frames;
        for (size_t i = 0; i < n; i++, pcm += channels) {
            int32_t sample = channels == 1 ? pcm[0] : ((int32_t)pcm[0] + pcm[1]) / 2;
            stereo[2*i] = stereo[2*i+1] = sample * gain / 10000;
            unsigned magnitude = abs((int)stereo[2*i]);
            if (magnitude > peak) peak = magnitude;
        }
        ESP_RETURN_ON_ERROR(send_frames(n), TAG, "I2S TX");
        measured_frames += n;
        if (measured_frames >= report_after) {
            ESP_LOGI(TAG, "PCM peak=%u/32768 after gain, volume=%u%%, TX OK", peak, volume);
            report_after = peak > 16 || !volume ? rate * 15 : rate;
            peak = measured_frames = 0;
        }
        frames -= n;
    }
    return ESP_OK;
}

esp_err_t audio_out_test(void)
{
    // Fixed low level, 750 Hz for 0.72 s with a 10 ms fade at both ends.
    enum { RATE = 48000, PERIOD = 64, BLOCKS = 180, FADE = RATE / 100 };
    audio_out_stop();
    ESP_LOGI(TAG, "Speaker test 750 Hz");
    int16_t wave[PERIOD], samples[DMA_FRAMES];
    for (int i = 0; i < PERIOD; ++i)
        wave[i] = (int16_t)(3200.0f * sinf(6.2831853f * i / PERIOD));
    esp_err_t err = ESP_OK;
    for (int b = 0; b < BLOCKS && err == ESP_OK; ++b) {
        for (int i = 0; i < DMA_FRAMES; ++i) {
            int t = b * DMA_FRAMES + i;
            int left = BLOCKS * DMA_FRAMES - 1 - t;
            int ramp = t < FADE ? t : left < FADE ? left : FADE;
            samples[i] = wave[t % PERIOD] * ramp / FADE;
        }
        err = audio_out_write(samples, DMA_FRAMES, 1, RATE, 100);
    }
    audio_out_stop();
    return err;
}
