#ifndef USER_MQTT_H
#define USER_MQTT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"
#include "mqtt_client.h"

/**
 * @file user_mqtt.h
 * @brief High-level MQTT client public interface.
 *
 * Encapsulates the initialization and event handling for the MQTT client.
 */

/**
 * @brief Initializes and connects the MQTT client.
 *
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t user_mqtt_init(void);

/**
 * @brief De-initializes and disconnects the MQTT client.
 *
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t user_mqtt_deinit(void);

/**
 * @brief Returns the global MQTT client handle.
 *
 * This function is used by other components (like sim4g_gps) to get the
 * client handle for publishing messages.
 *
 * @return esp_mqtt_client_handle_t The MQTT client handle.
 */
esp_mqtt_client_handle_t user_mqtt_get_client(void);

/**
 * @brief Callback for a message received on a subscribed topic.
 *
 * @param payload     Message bytes, NOT null-terminated.
 * @param payload_len Number of bytes in payload.
 */
typedef void (*user_mqtt_message_callback_t)(const char *payload,
                                             int payload_len);

/**
 * @brief Sets the function called when a message arrives on the OTA topic.
 *
 * The topic is CONFIG_USER_MQTT_OTA_TOPIC (empty = OTA commands off). The
 * payload is the HTTPS link to the new firmware image. The callback runs in
 * the MQTT task, so it must return quickly.
 *
 * @param callback Function to call, or NULL to ignore OTA commands.
 */
void user_mqtt_set_ota_command_callback(user_mqtt_message_callback_t callback);

/**
 * @brief Publishes a status message to the MQTT broker.
 *
 * @param payload The JSON payload string to publish.
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t user_mqtt_publish_status(const char *payload);

/**
 * @brief Publishes an alert message to the MQTT broker.
 *
 * @param payload The JSON payload string to publish.
 * @return esp_err_t ESP_OK on success, an error code otherwise.
 */
esp_err_t user_mqtt_publish_alert(const char *payload);

#ifdef __cplusplus
}
#endif

#endif // USER_MQTT_H
