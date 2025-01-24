#ifndef  bsp_board_h
#define  bsp_board_h

#include "main.h"


//key
// #define GPIO_INPUT_PIN_SEL  ((1ULL<<GPIO_NUM_4) | (1ULL<<GPIO_NUM_18))
// #define GPIO_OUTPUT_PIN_SEL  (1ULL<<GPIO_NUM_32) 

// #define ReadKey0  gpio_get_level(GPIO_NUM_4)
// #define ReadKey1  gpio_get_level(GPIO_NUM_18)

// #define Key0_BUTTON_NUM         4
// #define BUTTON_ACTIVE_LEVEL     0

// //led
// #define RMT_LED_STRIP_RESOLUTION_HZ 10000000 // 10MHz resolution, 1 tick = 0.1us (led strip needs a high resolution)
// #define RMT_LED_STRIP_GPIO_NUM      21

// #define EXAMPLE_LED_NUMBERS         1
// #define EXAMPLE_CHASE_SPEED_MS      10

//lcd_touch
#define BLK_GPIO_PIN GPIO_NUM_32
#define LCD_HOST  HSPI_HOST

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//////////////////// Please update the following configuration according to your LCD spec //////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#define EXAMPLE_LCD_PIXEL_CLOCK_HZ     (6 * 1000 * 1000)
#define EXAMPLE_LCD_BK_LIGHT_ON_LEVEL  1
#define EXAMPLE_LCD_BK_LIGHT_OFF_LEVEL !EXAMPLE_LCD_BK_LIGHT_ON_LEVEL
#define EXAMPLE_PIN_NUM_BK_LIGHT       -1
#define EXAMPLE_PIN_NUM_HSYNC          GPIO_NUM_NC
#define EXAMPLE_PIN_NUM_VSYNC          GPIO_NUM_NC
#define EXAMPLE_PIN_NUM_DE             4
#define EXAMPLE_PIN_NUM_PCLK           5
#define EXAMPLE_PIN_NUM_DATA0          17 // B0
#define EXAMPLE_PIN_NUM_DATA1          16 // B1
#define EXAMPLE_PIN_NUM_DATA2          15 // B2
#define EXAMPLE_PIN_NUM_DATA3          7 // B3
#define EXAMPLE_PIN_NUM_DATA4          6 // B4
#define EXAMPLE_PIN_NUM_DATA5          10 // G0
#define EXAMPLE_PIN_NUM_DATA6          9 // G1
#define EXAMPLE_PIN_NUM_DATA7          46 // G2
#define EXAMPLE_PIN_NUM_DATA8          3 // G3
#define EXAMPLE_PIN_NUM_DATA9          8 // G4
#define EXAMPLE_PIN_NUM_DATA10         18 // G5
#define EXAMPLE_PIN_NUM_DATA11         45  // R0
#define EXAMPLE_PIN_NUM_DATA12         48  // R1
#define EXAMPLE_PIN_NUM_DATA13         47 // R2
#define EXAMPLE_PIN_NUM_DATA14         21 // R3
#define EXAMPLE_PIN_NUM_DATA15         14 // R4
#define EXAMPLE_PIN_NUM_DISP_EN        -1

// The pixel number in horizontal and vertical
#define EXAMPLE_LCD_H_RES              480
#define EXAMPLE_LCD_V_RES              272

#if CONFIG_EXAMPLE_DOUBLE_FB
#define EXAMPLE_LCD_NUM_FB             2
#else
#define EXAMPLE_LCD_NUM_FB             1
#endif // CONFIG_EXAMPLE_DOUBLE_FB

#define EXAMPLE_LVGL_TICK_PERIOD_MS    2
#define EXAMPLE_LVGL_TASK_MAX_DELAY_MS 500
#define EXAMPLE_LVGL_TASK_MIN_DELAY_MS 1
#define EXAMPLE_LVGL_TASK_STACK_SIZE   (10 * 1024)
#define EXAMPLE_LVGL_TASK_PRIORITY     22

//touch
#define CONFIG_LCD_TOUCH_RST GPIO_NUM_NC
#define CONFIG_LCD_TOUCH_INT GPIO_NUM_40

#define EXAMPLE_TOUCH_I2C_SDA GPIO_NUM_39
#define EXAMPLE_TOUCH_I2C_SCL GPIO_NUM_38
#define EXAMPLE_TOUCH_I2C_CLK_HZ 400*1000
#define EXAMPLE_TOUCH_I2C_NUM    (I2C_NUM_1)


#endif