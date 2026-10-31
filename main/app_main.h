
/**
 * @file app_main.h
 * @brief Public API for the ESP32 Fall Detection System orchestrator.
 *
 * Declares functions to initialize the system and start application tasks.
 */

#ifndef APP_MAIN_H
#define APP_MAIN_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize all system components.
 *
 * This function performs the top-level initialization of NVS, sensors,
 * communication modules, connectivity, and internal managers. It should
 * be called once at the beginning of the application.
 *
 * @return
 *      - ESP_OK on success
 *      - error code otherwise
 */
esp_err_t app_system_init(void);

/**
 * @brief Start application tasks after system initialization.
 *
 * This function creates all FreeRTOS tasks required for the application
 * to operate, such as fall detection coordinator and MQTT status publisher.
 *
 * Should be called after app_system_init() completes successfully.
 */
void app_start_application(void);

#ifdef __cplusplus
}
#endif

#endif // APP_MAIN_H
