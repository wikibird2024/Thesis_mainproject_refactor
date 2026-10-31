#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "device_state.h"
#include "esp_log.h"
#include "json_payload.h"

static const char *TAG = "JSON_PAYLOAD";

/**
 * @brief Creates a JSON payload string for a periodic status update.
 *
 * This function retrieves the current device state from the device_state
 * and returns a dynamically allocated JSON string.
 *
 * @return A pointer to the dynamically allocated JSON string on success, or
 * NULL.
 */
char *json_payload_create_status(void) {
  // 1. Get data from the Data Manager
  device_state_t data;
  esp_err_t err = device_state_get(&data);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to get device data from Data Manager: %d", err);
    return NULL;
  }

  // 2. Create the JSON object
  cJSON *root = cJSON_CreateObject();
  if (!root) {
    ESP_LOGE(TAG, "Failed to create JSON object");
    return NULL;
  }

  // Use cJSON_AddNumberToObject directly for 64-bit integer
  cJSON_AddNumberToObject(root, "timestamp", (double)data.timestamp_ms);

  // 3. Add all data fields for a status update
  cJSON_AddStringToObject(root, "device_id", data.device_id);
  cJSON_AddBoolToObject(root, "fall_detected", data.fall_detected);

  // Logic đã được refactor: Luôn thêm các trường tọa độ
  if (data.gps_data.has_gps_fix) {
    cJSON_AddNumberToObject(root, "latitude", data.gps_data.latitude);
    cJSON_AddNumberToObject(root, "longitude", data.gps_data.longitude);
  } else {
    cJSON_AddNumberToObject(root, "latitude", 0.0);
    cJSON_AddNumberToObject(root, "longitude", 0.0);
  }

  cJSON_AddBoolToObject(root, "has_gps_fix", data.gps_data.has_gps_fix);

  // 4. Print the JSON object to a string
  char *json_str = cJSON_PrintUnformatted(root);
  if (!json_str) {
    ESP_LOGE(TAG, "Failed to print JSON string");
  }

  // 5. Free the memory used by cJSON
  cJSON_Delete(root);

  ESP_LOGI(TAG, "Created status payload: %s", json_str);
  return json_str;
}

//---

/**
 * @brief Creates a JSON payload string for a fall alert.
 *
 * This function retrieves the current device state and creates a specific
 * alert payload.
 *
 * @return A pointer to the dynamically allocated JSON string on success, or
 * NULL.
 */
char *json_payload_create_alert(void) {
  // 1. Get data from the Data Manager
  device_state_t data;
  esp_err_t err = device_state_get(&data);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to get device data from Data Manager: %d", err);
    return NULL;
  }

  // 2. Create the JSON object
  cJSON *root = cJSON_CreateObject();
  if (!root) {
    ESP_LOGE(TAG, "Failed to create JSON object");
    return NULL;
  }

  // Add only the essential data for an alert
  cJSON_AddNumberToObject(root, "timestamp", (double)data.timestamp_ms);
  cJSON_AddStringToObject(root, "device_id", data.device_id);
  cJSON_AddBoolToObject(root, "fall_detected", data.fall_detected);

  // Logic đã được refactor: Luôn thêm các trường tọa độ
  if (data.gps_data.has_gps_fix) {
    cJSON_AddNumberToObject(root, "latitude", data.gps_data.latitude);
    cJSON_AddNumberToObject(root, "longitude", data.gps_data.longitude);
  } else {
    cJSON_AddNumberToObject(root, "latitude", 0.0);
    cJSON_AddNumberToObject(root, "longitude", 0.0);
  }

  // Thêm trường has_gps_fix để backend biết tính hợp lệ của tọa độ
  cJSON_AddBoolToObject(root, "has_gps_fix", data.gps_data.has_gps_fix);

  // 3. Print the JSON object to a string
  char *json_str = cJSON_PrintUnformatted(root);
  if (!json_str) {
    ESP_LOGE(TAG, "Failed to print JSON string");
  }

  // 4. Free the memory used by cJSON
  cJSON_Delete(root);

  ESP_LOGI(TAG, "Created alert payload: %s", json_str);
  return json_str;
}
