#pragma once

#include "esp_err.h"

/**
 * Initialize Wi-Fi in STA mode and connect.
 * Blocks until connected or max retries exceeded.
 */
esp_err_t wifi_init_sta(void);
