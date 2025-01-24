#ifndef lcd_touch_h
#define lcd_touch_h


#include "main.h"

void Touch_init(void );
extern esp_lcd_touch_handle_t tp;
void example_lvgl_touch_cb(lv_indev_drv_t * drv, lv_indev_data_t * data);




#endif