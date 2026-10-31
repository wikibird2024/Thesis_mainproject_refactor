/**
 * @file device_state.h
 * @brief Thread-safe management of device state data.
 *
 * This component provides a set of functions to access and modify the central
 * device state in a thread-safe manner using a FreeRTOS mutex.
 */
#ifndef DEVICE_STATE_H
#define DEVICE_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "device_state_types.h"
#include "esp_err.h"

// Note: The empty includes have been removed for code hygiene.

/**
 * @brief Initializes the data management module.
 *
 * This function creates the data mutex and initializes the device's state.
 * It must be called before any other device_state function.
 * @return esp_err_t Returns ESP_OK on successful initialization, ESP_FAIL on
 * error.
 */
esp_err_t device_state_init(void);

/**
 * @brief Deinitializes the data management module.
 *
 * This function releases the mutex and other resources used by the module.
 */
void device_state_deinit(void);

/**
 * @brief Gets a copy of the current device state.
 *
 * This function is thread-safe and copies the entire state to the provided
 * structure.
 * @param[out] state A pointer to the device_state_t structure to store the
 * copy.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if state is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_get(device_state_t *state);

/**
 * @brief Sets the entire device state.
 *
 * This function is thread-safe and allows updating all fields of the state at
 * once.
 * @param state A pointer to the device_state_t structure with the new data.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if state is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_set(const device_state_t *state);

/**
 * @brief Gets the current fall detection status.
 * @return bool Returns true if a fall is detected, false otherwise.
 */
bool device_state_is_fall_detected(void);

/**
 * @brief Gets the current GPS data.
 *
 * This function is thread-safe and copies the GPS data to the provided
 * structure.
 * @param[out] data A pointer to the gps_location_t structure to store the data.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if data is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_get_gps(gps_location_t *data);

/**
 * @brief Gets the current WiFi connection status.
 * @return bool Returns true if WiFi is connected, false otherwise.
 */
bool device_state_is_wifi_connected(void);

/**
 * @brief Gets the current MQTT connection status.
 * @return bool Returns true if MQTT is connected, false otherwise.
 */
bool device_state_is_mqtt_connected(void);

/**
 * @brief Get the device ID.
 * @param[out] id_buffer A buffer to copy the device ID into.
 * @param buffer_size The size of the provided buffer.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if buffer is
 * NULL or size is 0, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_get_device_id(char *id_buffer, size_t buffer_size);

/**
 * @brief Sets the fall detection status.
 * @param status The new fall status (true for detected, false for clear).
 * @return esp_err_t Returns ESP_OK on success, or ESP_FAIL if mutex acquisition
 * fails.
 */
esp_err_t device_state_set_fall_detected(bool status);

/**
 * @brief Sets the GPS data.
 *
 * This function is thread-safe and updates the internal GPS data.
 * @param data A pointer to the gps_location_t structure containing the new data.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if data is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_set_gps(const gps_location_t *data);

/**
 * @brief Sets the WiFi connection status.
 * @param connected The new connection status (true for connected, false for
 * disconnected).
 * @return esp_err_t Returns ESP_OK on success, or ESP_FAIL if mutex acquisition
 * fails.
 */
esp_err_t device_state_set_wifi_connected(bool connected);

/**
 * @brief Sets the MQTT connection status.
 * @param connected The new connection status (true for connected, false for
 * disconnected).
 * @return esp_err_t Returns ESP_OK on success, or ESP_FAIL if mutex acquisition
 * fails.
 */
esp_err_t device_state_set_mqtt_connected(bool connected);

/**
 * @brief Sets the SIM registration status.
 * @param registered The new registration status (true for registered, false
 * otherwise).
 * @return esp_err_t Returns ESP_OK on success, or ESP_FAIL if mutex acquisition
 * fails.
 */
esp_err_t device_state_set_sim_registered(bool registered);

/**
 * @brief Sets the device ID.
 * @param id A pointer to the device ID string.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if id is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_set_device_id(const char *id);

// ──────────────────────────────────────────────────────────────────────────
// THÊM: API Quản lý Số điện thoại cảnh báo (Alert Phone Number)
// ──────────────────────────────────────────────────────────────────────────

/**
 * @brief Sets the alert phone number.
 *
 * This function is thread-safe and updates the internal alert phone number.
 * @param number The target phone number as a null-terminated string.
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if number is
 * NULL, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_set_phone_number(const char *number);

/**
 * @brief Gets the current alert phone number.
 *
 * This function is thread-safe and copies the phone number to the provided
 * buffer.
 * @param[out] buffer A buffer to copy the phone number into.
 * @param buffer_size The size of the provided buffer (e.g., 16 bytes).
 * @return esp_err_t Returns ESP_OK on success, ESP_ERR_INVALID_ARG if buffer is
 * NULL or size is 0, or ESP_FAIL if mutex acquisition fails.
 */
esp_err_t device_state_get_phone_number(char *buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif // DEVICE_STATE_H
