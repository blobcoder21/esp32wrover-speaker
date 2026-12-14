#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "esp32wrover-speaker";

void app_main(void)
{
    ESP_LOGI(TAG, "Blank ESP32-WROVER speaker project initialized");
    ESP_LOGI(TAG, "No audio playback implemented yet.");

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
