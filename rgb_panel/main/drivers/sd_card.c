#include "sd_card.h"
#include "board.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "esp_check.h"

// Only the playback task owns the mount. Close every file before rescan.
esp_err_t sd_card_remount(void)
{
    static bool bus_ready;
    static sdmmc_card_t *card;
    if (card) {
        ESP_RETURN_ON_ERROR(esp_vfs_fat_sdcard_unmount(SD_ROOT, card), "sd", "unmount");
        card = NULL;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST;
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;
    if (!bus_ready) {
        const spi_bus_config_t bus = {
            .mosi_io_num = SD_MOSI, .miso_io_num = SD_MISO, .sclk_io_num = SD_SCLK,
            .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096,
        };
        ESP_RETURN_ON_ERROR(spi_bus_initialize(host.slot, &bus, SPI_DMA_CH_AUTO),
                            "sd", "SPI2");
        bus_ready = true;
    }
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = host.slot;
    slot.gpio_cs = SD_CS;
    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false, .max_files = 6,
        .allocation_unit_size = 16 * 1024,
    };
    sdmmc_card_t *found = NULL;
    ESP_RETURN_ON_ERROR(esp_vfs_fat_sdspi_mount(SD_ROOT, &host, &slot, &mount, &found),
                        "sd", "check card / FAT32");
    card = found;
    ESP_LOGI("sd", "Mounted %s on SPI2", SD_ROOT);
    return ESP_OK;
}
