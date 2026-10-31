/**
 * @file device_state.c
 * @brief Thread-safe device state management implementation.
 *
 * Provides centralized access and update functions for device-wide state
 * including fall detection, GPS data, WiFi/MQTT status, and device ID.
 * Uses FreeRTOS mutex for thread safety.
 */

#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <string.h>

#include "device_state.h"
// Bỏ qua #include "sim4g_gps.h" vì nó không cần thiết trong device_state.c

// ──────────────────────────────────────────────────────────────────────────
// Static Shared Resources
// ──────────────────────────────────────────────────────────────────────────
static const char *TAG = "DEVICE_STATE";
static device_state_t s_device_state;
static SemaphoreHandle_t s_data_mutex;

// ──────────────────────────────────────────────────────────────────────────
// Internal Helper Functions
// ──────────────────────────────────────────────────────────────────────────

/**
 * @brief Helper function to safely update any field in s_device_state.
 *
 * This function acquires the mutex, copies the new data to the target field,
 * updates the timestamp, and releases the mutex.
 *
 * @param target_ptr Pointer to the field to be updated.
 * @param source_ptr Pointer to the new data.
 * @param size Size of the data to copy.
 * @return esp_err_t Returns ESP_OK on success, or ESP_FAIL on timeout.
 */
static esp_err_t device_state_update_field(void *target_ptr,
                                           const void *source_ptr,
                                           size_t size) {
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    memcpy(target_ptr, source_ptr, size);
    s_device_state.timestamp_ms = esp_timer_get_time() / 1000;
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in update_field.");
  }
  return ret;
}

// ──────────────────────────────────────────────────────────────────────────
// Public Functions
// ──────────────────────────────────────────────────────────────────────────

esp_err_t device_state_init(void) {
  s_data_mutex = xSemaphoreCreateMutex();
  if (s_data_mutex == NULL) {
    ESP_LOGE(TAG, "Failed to create mutex");
    return ESP_FAIL;
  }
  memset(&s_device_state, 0, sizeof(device_state_t));
  snprintf(s_device_state.device_id, sizeof(s_device_state.device_id),
           "ESP32_DEV_%06lX", (unsigned long)esp_random() % 0xFFFFFF);
  ESP_LOGI(TAG, "Data Manager initialized successfully with ID: %s",
           s_device_state.device_id);
  return ESP_OK;
}

void device_state_deinit(void) {
  if (s_data_mutex != NULL) {
    vSemaphoreDelete(s_data_mutex);
    s_data_mutex = NULL;
    ESP_LOGI(TAG, "Data Manager deinitialized");
  }
}

esp_err_t device_state_get(device_state_t *state) {
  if (state == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    memcpy(state, &s_device_state, sizeof(device_state_t));
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_device_state.");
  }
  return ret;
}

bool device_state_is_fall_detected(void) {
  bool status = false;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    status = s_device_state.fall_detected;
    xSemaphoreGive(s_data_mutex);
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_fall_status.");
  }
  return status;
}

esp_err_t device_state_get_gps(gps_location_t *data) {
  if (data == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    memcpy(data, &s_device_state.gps_data, sizeof(gps_location_t));
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_gps_data.");
  }
  return ret;
}

bool device_state_is_wifi_connected(void) {
  bool status = false;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    status = s_device_state.wifi_connected;
    xSemaphoreGive(s_data_mutex);
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_wifi_status.");
  }
  return status;
}

bool device_state_is_mqtt_connected(void) {
  bool status = false;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    status = s_device_state.mqtt_connected;
    xSemaphoreGive(s_data_mutex);
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_mqtt_status.");
  }
  return status;
}

esp_err_t device_state_get_device_id(char *id_buffer, size_t buffer_size) {
  if (id_buffer == NULL || buffer_size == 0) {
    return ESP_ERR_INVALID_ARG;
  }
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    strncpy(id_buffer, s_device_state.device_id, buffer_size - 1);
    id_buffer[buffer_size - 1] = '\0';
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_device_id.");
  }
  return ret;
}

// ──────────────────────────────────────────────────────────────────────────
// Setter Functions
// ──────────────────────────────────────────────────────────────────────────

esp_err_t device_state_set(const device_state_t *state) {
  if (state == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    s_device_state = *state;
    s_device_state.timestamp_ms = esp_timer_get_time() / 1000;
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in set_device_state.");
  }
  return ret;
}

esp_err_t device_state_set_fall_detected(bool state) {
  return device_state_update_field(&s_device_state.fall_detected, &state,
                                   sizeof(bool));
}

esp_err_t device_state_set_gps(const gps_location_t *data) {
  if (data == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  return device_state_update_field(&s_device_state.gps_data, data,
                                   sizeof(gps_location_t));
}

esp_err_t device_state_set_wifi_connected(bool connected) {
  return device_state_update_field(&s_device_state.wifi_connected, &connected,
                                   sizeof(bool));
}

esp_err_t device_state_set_mqtt_connected(bool connected) {
  return device_state_update_field(&s_device_state.mqtt_connected, &connected,
                                   sizeof(bool));
}

esp_err_t device_state_set_sim_registered(bool registered) {
  return device_state_update_field(&s_device_state.sim_registered, &registered,
                                   sizeof(bool));
}

esp_err_t device_state_set_device_id(const char *id) {
  if (id == NULL) {
    return ESP_ERR_INVALID_ARG;
  }
  // Cần phải xử lý chuỗi an toàn
  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    strncpy(s_device_state.device_id, id, sizeof(s_device_state.device_id) - 1);
    s_device_state.device_id[sizeof(s_device_state.device_id) - 1] = '\0';
    s_device_state.timestamp_ms = esp_timer_get_time() / 1000;
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in set_device_id.");
  }
  return ret;
}

// ──────────────────────────────────────────────────────────────────────────
// THÊM: Triển khai API Quản lý Số điện thoại cảnh báo
// ──────────────────────────────────────────────────────────────────────────

esp_err_t device_state_set_phone_number(const char *number) {
  if (number == NULL) {
    return ESP_ERR_INVALID_ARG;
  }

  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    // Dùng strncpy để đảm bảo an toàn buffer cho chuỗi
    strncpy(s_device_state.alert_phone_number, number,
            sizeof(s_device_state.alert_phone_number) - 1);
    s_device_state
        .alert_phone_number[sizeof(s_device_state.alert_phone_number) - 1] =
        '\0';
    s_device_state.timestamp_ms = esp_timer_get_time() / 1000;
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in set_phone_number.");
  }
  return ret;
}

esp_err_t device_state_get_phone_number(char *buffer, size_t buffer_size) {
  if (buffer == NULL || buffer_size == 0) {
    return ESP_ERR_INVALID_ARG;
  }

  esp_err_t ret = ESP_FAIL;
  if (xSemaphoreTake(s_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    // Dùng strncpy để sao chép vào buffer do người dùng cung cấp
    strncpy(buffer, s_device_state.alert_phone_number, buffer_size - 1);
    buffer[buffer_size - 1] = '\0'; // Đảm bảo kết thúc null
    xSemaphoreGive(s_data_mutex);
    ret = ESP_OK;
  } else {
    ESP_LOGW(TAG, "Mutex acquisition timed out in get_phone_number.");
  }
  return ret;
}
