#ifndef __main__h
#define __main__h


//系统组件
#include <string.h>
#include <stdint.h>
#include "esp_log.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "esp_err.h"
#include "esp_lcd_touch.h"
#include "esp_sleep.h"



// #include "led_strip_encoder.h"
// #include "driver/rmt_tx.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"



//freertos 组件
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

//esp_components
// #include "esp_lcd_touch_cst816s.h"
// #include "iot_button.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "lvgl.h"


//Bsp_components 外设组件
// #include "led.h"
// #include "timer.h"
// #include "key.h"
// #include "muti_button.h"
// #include "SPI_LCD.h"
#include "lcd_touch.h"
#include "rgb.h"

//bsp_board
#include "bsp_board.h"

//

#endif