/*
 * SPDX-FileCopyrightText: 2022-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "main.h"
#include "lv_demos.h"

#include "ui.h"
#include "ui_helpers.h"

void app_main(void)
{
    rgb_init();
	ui_init();
	//lv_demo_widgets();
    //lv_demo_benchmark();
    //lv_demo_music();
    while (1) {
        lv_timer_handler();
        vTaskDelay(2);
    }
}
