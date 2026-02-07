#pragma once

#include "esp_err.h"

/**
 * Initialize MQTT client with TLS mutual auth and connect to AWS IoT Core.
 * Starts publishing loop on successful connection.
 */
esp_err_t mqtt_aws_init(void);
