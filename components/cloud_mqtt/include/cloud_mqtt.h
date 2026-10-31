#ifndef CLOUD_MQTT_H
#define CLOUD_MQTT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"
#include "mqtt_client.h"

/**
 * @file cloud_mqtt.h
 * @brief High-level MQTT client public interface.
 *
 * Encapsulates the initialization and event handling for the MQTT client.
 */

/**
 * @brief Initializes and connects the MQTT client.
 *
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t cloud_mqtt_init(void);

/**
 * @brief De-initializes and disconnects the MQTT client.
 *
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t cloud_mqtt_deinit(void);

/**
 * @brief Returns the global MQTT client handle.
 *
 * This function is used by other components (like sim4g_gps) to get the
 * client handle for publishing messages.
 *
 * @return esp_mqtt_client_handle_t The MQTT client handle.
 */
esp_mqtt_client_handle_t cloud_mqtt_get_client(void);

/**
 * @brief Publishes a status message to the MQTT broker.
 *
 * @param payload The JSON payload string to publish.
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t cloud_mqtt_publish_status(const char *payload);

/**
 * @brief Publishes an alert message to the MQTT broker.
 *
 * @param payload The JSON payload string to publish.
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t cloud_mqtt_publish_alert(const char *payload);

#ifdef __cplusplus
}
#endif

#endif // CLOUD_MQTT_H
