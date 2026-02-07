#include "mqtt.h"
#include <string.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "driver/gpio.h"

static const char *TAG = "mqtt";

#define PUB_TOPIC   "esp32/pub"
#define SUB_TOPIC   "esp32/sub"
#define CLIENT_ID   "esp32s3-prototype"
#define LED_GPIO    GPIO_NUM_2

// Certs embedded via component CMakeLists.txt
extern const uint8_t root_ca_pem_start[]     asm("_binary_AmazonRootCA1_pem_start");
extern const uint8_t root_ca_pem_end[]       asm("_binary_AmazonRootCA1_pem_end");
extern const uint8_t device_cert_pem_start[] asm("_binary_device_cert_pem_start");
extern const uint8_t device_cert_pem_end[]   asm("_binary_device_cert_pem_end");
extern const uint8_t private_key_pem_start[] asm("_binary_private_pem_key_start");
extern const uint8_t private_key_pem_end[]   asm("_binary_private_pem_key_end");

static esp_mqtt_client_handle_t client = NULL;
static bool connected = false;

static void led_init(void)
{
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(LED_GPIO, 0);
}

static void led_set(bool on)
{
    gpio_set_level(LED_GPIO, on ? 1 : 0);
}

static void publish_task(void *pvParameters)
{
    int msg_id = 0;
    char payload[128];

    while (1) {
        if (connected) {
            snprintf(payload, sizeof(payload),
                     "{\"device\":\"esp32s3\",\"msg_id\":%d,\"status\":\"online\"}",
                     msg_id++);
            int ret = esp_mqtt_client_publish(client, PUB_TOPIC, payload, 0, 1, 0);
            if (ret >= 0) {
                ESP_LOGI(TAG, "Published to %s: %s", PUB_TOPIC, payload);
            } else {
                ESP_LOGW(TAG, "Publish failed");
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                                int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Connected to AWS IoT Core");
        connected = true;
        led_set(true);
        esp_mqtt_client_subscribe(client, SUB_TOPIC, 1);
        ESP_LOGI(TAG, "Subscribed to %s", SUB_TOPIC);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Disconnected from AWS IoT Core");
        connected = false;
        led_set(false);
        break;

    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "Received on %.*s: %.*s",
                 event->topic_len, event->topic,
                 event->data_len, event->data);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT error type: %d", event->error_handle->error_type);
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGE(TAG, "TLS error: 0x%04x, TLS stack: 0x%04x",
                     event->error_handle->esp_tls_last_esp_err,
                     event->error_handle->esp_tls_stack_err);
        }
        break;

    default:
        break;
    }
}

esp_err_t mqtt_aws_init(void)
{
    led_init();

    char broker_uri[128];
    snprintf(broker_uri, sizeof(broker_uri), "mqtts://%s:8883", CONFIG_AWS_IOT_ENDPOINT);

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = broker_uri,
            .verification.certificate = (const char *)root_ca_pem_start,
        },
        .credentials = {
            .client_id = CLIENT_ID,
            .authentication = {
                .certificate = (const char *)device_cert_pem_start,
                .key = (const char *)private_key_pem_start,
            },
        },
    };

    client = esp_mqtt_client_init(&mqtt_cfg);
    if (client == NULL) {
        ESP_LOGE(TAG, "Failed to init MQTT client");
        return ESP_FAIL;
    }

    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);

    xTaskCreate(publish_task, "publish_task", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "MQTT client started, connecting to %s", CONFIG_AWS_IOT_ENDPOINT);
    return ESP_OK;
}
