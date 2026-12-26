idf_component_register(
    SRCS "app_main.c" "board/board.c"
         "drivers/display.c" "drivers/touch.c" "drivers/audio_out.c" "drivers/sd_card.c"
         "player/library.c" "player/media.c" "player/stream.c" "player/player.c"
         "ui/player_ui.c" "ui/han16.c"
    INCLUDE_DIRS "board" "drivers" "player" "ui"
    PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_sdspi
                  esp_driver_i2s esp_driver_pcnt esp_lcd esp_timer fatfs sdmmc
    EMBED_FILES "ui/han16.bin"
)
