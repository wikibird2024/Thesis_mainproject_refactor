// sim4g_gps.c - Component API Implementation

#include "sim4g_gps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_gps_logic.h"
#include "sim4g_network_logic.h"
#include <string.h>

static const char *TAG = "SIM4G_GPS_API";
// ĐÃ XÓA: s_phone_number_mutex và s_phone_number KHÔNG CÒN CẦN THIẾT. (Đã sửa
// lỗi kiến trúc)

// -----------------------------------------------------------------------------
// Initialization
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_init(void) {
  ESP_LOGD(TAG, "Starting SIM4G GPS component initialization...");

  // Khởi tạo các lớp logic và driver theo thứ tự dependency:
  // 1. Driver AT (cấp thấp nhất)
  esp_err_t err = sim4g_at_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "SIM4G AT driver initialization failed: %s.",
             esp_err_to_name(err));
    return err;
  }

  // 2. Network Logic (dùng AT driver để cấu hình mạng/SMS)
  err = sim4g_network_logic_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "SIM4G network logic initialization failed: %s.",
             esp_err_to_name(err));
    // Nên cân nhắc gọi sim4g_at_deinit() tại đây
    return err;
  }

  // 3. GPS Logic (dùng AT driver để lấy tọa độ)
  err = sim4g_gps_logic_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "SIM4G GPS logic initialization failed: %s.",
             esp_err_to_name(err));
    // Nên cân nhắc gọi sim4g_at_deinit() và sim4g_network_logic_deinit() tại
    // đây
    return err;
  }

  ESP_LOGI(TAG, "SIM4G GPS component initialized successfully.");
  return ESP_OK;
}

// -----------------------------------------------------------------------------
// GPS API
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_request_location(sim4g_gps_data_callback_t callback) {
  // Lớp API mỏng: Chỉ chuyển tiếp cuộc gọi tới Logic Layer
  ESP_LOGI(TAG,
           "API received request for GPS location. Passing to logic layer.");

  esp_err_t err = sim4g_gps_logic_request_location(callback);

  if (err != ESP_OK) {
    ESP_LOGE(TAG, "API failed to queue GPS request to logic layer: %s.",
             esp_err_to_name(err));
  } else {
    ESP_LOGD(TAG, "API successfully passed GPS request to logic layer.");
  }

  return err;
}

// -----------------------------------------------------------------------------
// SMS API
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_send_sms(const char *phone_number, const char *message,
                             sim4g_network_sms_callback_t callback) {

  // 1. Kiểm tra tham số đầu vào cơ bản (Input Validation)
  if (!phone_number || strlen(phone_number) == 0) {
    ESP_LOGW(TAG, "SMS not sent, phone number is NULL or empty.");
    return ESP_ERR_INVALID_ARG;
  }

  // 2. Chuyển tiếp cuộc gọi tới Network Logic Layer
  ESP_LOGI(TAG,
           "API received request to send SMS to %s. Passing to network logic.",
           phone_number);

  // Logic gửi SMS được chuyển xuống lớp network_logic, không cần quản lý mutex
  // ở đây.
  ESP_LOGD(TAG, "Attempting to send SMS: '%.50s...'", message);

  esp_err_t err = sim4g_network_logic_send_sms(phone_number, message, callback);

  if (err != ESP_OK) {
    ESP_LOGE(TAG, "API failed to queue SMS send request: %s.",
             esp_err_to_name(err));
  } else {
    ESP_LOGD(TAG, "API successfully passed SMS request to logic layer.");
  }

  return err;
}
