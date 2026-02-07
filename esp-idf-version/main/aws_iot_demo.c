#include <stdio.h>
#include "esp_log.h"
#include "esp_system.h"
#include "wifi.h"
#include "mqtt.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "ESP32-S3 AWS IoT Demo (ESP-IDF)");

    if (wifi_init_sta() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi failed, restarting...");
        esp_restart();
    }

    if (mqtt_aws_init() != ESP_OK) {
        ESP_LOGE(TAG, "MQTT init failed, restarting...");
        esp_restart();
    }

    ESP_LOGI(TAG, "System running. Publishing every 5s.");
}

