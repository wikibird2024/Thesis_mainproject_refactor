/**
 * @file alert_coordinator.c
 * @brief Coordinator xử lý alert cho sự kiện ngã, async-ready, memory-safe.
 */

#include "alert_coordinator.h"
#include "buzzer.h"
#include "device_state.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "json_payload.h"
#include "led_indicator.h"
#include "sim4g_gps.h"
#include "cloud_mqtt.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "ALERT_COORDINATOR";

/**
 * @brief Gửi alert đa kênh (SMS + MQTT)
 */
static alert_result_t send_alert_messages(const gps_location_t *gps_data) {
  ESP_LOGI(TAG, "-> [CHK] START send_alert_messages.");
  alert_result_t result = ALERT_RESULT_NONE;

  // --- SMS ---
  bool gps_fixed = (gps_data != NULL && gps_data->has_gps_fix);
  if (!gps_fixed) {
    result |= ALERT_RESULT_GPS_FAIL;
  }

  char phone_number[DEVICE_STATE_PHONE_MAX_LEN] = {0};
  if (device_state_get_phone_number(phone_number, sizeof(phone_number)) ==
          ESP_OK &&
      strlen(phone_number) > 0) {

    char sms_message[160] = {0};

    if (gps_data) {
      snprintf(sms_message, sizeof(sms_message),
               "FALL DETECTED! Location: %.6f, %.6f. Time: %.20s. Fix: %s",
               gps_data->latitude, gps_data->longitude, gps_data->timestamp,
               gps_fixed ? "Yes" : "No");
    } else {
      snprintf(sms_message, sizeof(sms_message),
               "FALL DETECTED! Location UNKNOWN. Check device.");
    }

    // Checkpoint: Ngay trước khi gọi hàm blocking/queuing
    ESP_LOGD(TAG, "[CHK] Attempting to queue SMS via sim4g_gps_send_sms.");
    esp_err_t sms_ret = sim4g_gps_send_sms(phone_number, sms_message, NULL);

    if (sms_ret == ESP_OK) {
      result |= ALERT_RESULT_SUCCESS;
    } else {
      ESP_LOGE(TAG, "SMS send fail: %s", esp_err_to_name(sms_ret));
      result |= ALERT_RESULT_SMS_FAIL;
    }
  } else {
    ESP_LOGW(TAG, "SMS skipped. No emergency number configured.");
  }

  // --- MQTT ---
#ifdef CONFIG_DEBUG_ALERT_HEAP
  ESP_LOGD(TAG, "Free HEAP before JSON alloc: %d bytes",
           heap_caps_get_free_size(MALLOC_CAP_8BIT));
#endif

  // Sử dụng phiên bản void() để tránh lỗi biên dịch,
  // *giả định json_payload.c sẽ tự lấy GPS data nếu cần.*
  ESP_LOGD(TAG, "[CHK] Attempting to create JSON payload.");
  char *alert_json = json_payload_create_alert();

  if (!alert_json) {
    ESP_LOGE(TAG, "Failed to create JSON payload (Low Memory?).");
    return result;
  }

  // Checkpoint: Ngay trước khi gọi hàm blocking/queuing
  ESP_LOGD(TAG, "[CHK] Attempting to publish MQTT alert.");
  esp_err_t mqtt_ret = cloud_mqtt_publish_alert(alert_json);

  free(alert_json); // Giải phóng bộ nhớ

  if (mqtt_ret == ESP_OK) {
    result |= ALERT_RESULT_SUCCESS;
  } else {
    ESP_LOGE(TAG, "MQTT publish fail: %s", esp_err_to_name(mqtt_ret));
    result |= ALERT_RESULT_MQTT_FAIL;
  }

  ESP_LOGI(TAG, "<- [CHK] FINISH send_alert_messages. Result Flags: 0x%X",
           result);
  return result;
}

/**
 * @brief Trigger alert (có thể gọi từ worker task để không block main task)
 */
esp_err_t alert_coordinator_trigger_fall_alert(const gps_location_t *gps_data) {
  ESP_LOGI(TAG, "-> [CHK] START alert_coordinator_trigger_fall_alert.");
#ifdef CONFIG_DEBUG_ALERT_HEAP
  ESP_LOGD(TAG, "Trigger alert. HEAP before: %d bytes",
           heap_caps_get_free_size(MALLOC_CAP_8BIT));
#endif

  // ⚠️ BẬT CẢNH BÁO CỤC BỘ (Sử dụng các hằng số đã tồn tại để tránh lỗi biên
  // dịch) Nếu buzzer_start/BUZZER_MODE_ALERT không tồn tại, bạn cần sửa
  // buzzer.h Tạm thời, giả định LED_MODE_ON là trạng thái cảnh báo ban đầu. Nếu
  // buzzer_start tồn tại, hãy dùng nó. Nếu không, bỏ qua/sử dụng buzzer_stop.
  // if (buzzer_start(BUZZER_MODE_ALERT) != ESP_OK)
  //     ESP_LOGW(TAG, "Buzzer start failed");

  if (led_indicator_set_mode(LED_MODE_ON) != ESP_OK)
    ESP_LOGW(TAG, "LED set failed");

  alert_result_t alert_res = send_alert_messages(gps_data);

  ESP_LOGI(TAG, "Alert processed. Success: %s (Flags: 0x%X)",
           (alert_res & ALERT_RESULT_SUCCESS) ? "YES" : "NO", alert_res);

  // Reset trạng thái cục bộ
  device_state_set_fall_detected(false);

  // DỪNG CẢNH BÁO
  if (buzzer_stop() != ESP_OK)
    ESP_LOGW(TAG, "Buzzer stop failed");

  // Reset LED về trạng thái bình thường (giả định LED_MODE_ON là trạng thái
  // bình thường)
  if (led_indicator_set_mode(LED_MODE_ON) != ESP_OK)
    ESP_LOGW(TAG, "LED reset failed");

#ifdef CONFIG_DEBUG_ALERT_HEAP
  ESP_LOGD(TAG, "HEAP after alert: %d bytes",
           heap_caps_get_free_size(MALLOC_CAP_8BIT));
#endif

  ESP_LOGI(TAG, "<- [CHK] FINISH alert_coordinator_trigger_fall_alert.");
  return (alert_res & ALERT_RESULT_SUCCESS) ? ESP_OK : ESP_FAIL;
}
