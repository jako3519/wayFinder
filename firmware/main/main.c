#include "bike_app.h"
#include "bike_ui.h"
#include "lvgl.h"

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

extern void board_esp32s3_init(void);

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    board_esp32s3_init();

    EXT_RAM_BSS_ATTR static bike_app_t app;
    bike_app_init(&app);
    bike_ui_init(&app);

    while (1) {
        bike_app_tick(&app);
        bike_ui_refresh(&app);
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(app.ui.low_cpu ? 40 : 10));
    }
}
