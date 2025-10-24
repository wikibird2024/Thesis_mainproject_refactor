
/**
 * @file main.c
 * @brief Entry point for the ESP32 Fall Detection System.
 *
 * Delegates system startup and application launch to app_main.c.
 */

#include "app_main.h"
#include "esp_log.h"

static const char *TAG = "MAIN";

void app_main(void) {
  ESP_LOGI(TAG, "Application entry point reached.");

  if (app_system_init() != ESP_OK) {
    ESP_LOGE(TAG, "System initialization failed. Halting.");
    return;
  }

  app_start_application();
}
