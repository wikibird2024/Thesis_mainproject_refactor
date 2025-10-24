// buzzer.c - Active buzzer component using ESP-IDF (LEDC PWM)
#include "buzzer.h"
#include "comm_pwm.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#define BUZZER_GPIO CONFIG_BUZZER_GPIO
#define BUZZER_DUTY CONFIG_BUZZER_DUTY
#define BUZZER_FREQ_HZ CONFIG_BUZZER_FREQ
// ĐÃ XÓA: #define BUZZER_ALERT_DURATION_MS CONFIG_BUZZER_ALERT_DURATION_MS

static const char *TAG = "buzzer";
static bool buzzer_initialized = false;
static ledc_channel_t s_buzzer_pwm_channel;

esp_err_t buzzer_init(void) {
  if (buzzer_initialized) {
    ESP_LOGW(TAG, "Buzzer already initialized.");
    return ESP_OK;
  }
  // Khởi tạo PWM cho buzzer
  esp_err_t ret =
      comm_pwm_init(BUZZER_GPIO, BUZZER_FREQ_HZ, &s_buzzer_pwm_channel);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Failed to initialize PWM for buzzer: %s",
             esp_err_to_name(ret));
    return ret;
  }

  buzzer_initialized = true;
  ESP_LOGI(TAG, "Buzzer initialized on GPIO %d with freq %d Hz", BUZZER_GPIO,
           BUZZER_FREQ_HZ);
  return ESP_OK;
}

// HÀM MỚI: Sử dụng giá trị Kconfig để gọi buzzer_beep()
esp_err_t buzzer_activate(void) {
  if (!buzzer_initialized) {
    ESP_LOGE(TAG, "Buzzer is not initialized.");
    return ESP_ERR_INVALID_STATE;
  }

  // Gọi hàm cốt lõi buzzer_beep() với giá trị Kconfig.
  return buzzer_beep(CONFIG_BUZZER_ALERT_DURATION_MS);
}

esp_err_t buzzer_beep(uint32_t duration_ms) {
  if (!buzzer_initialized) {
    ESP_LOGE(TAG, "Buzzer is not initialized.");
    return ESP_ERR_INVALID_STATE;
  }
  ESP_LOGI(TAG, "Beeping for %" PRIu32 " ms", duration_ms);
  // Bật buzzer bằng cách đặt chu kỳ nhiệm vụ
  esp_err_t ret = comm_pwm_set_duty_cycle(s_buzzer_pwm_channel, BUZZER_DUTY);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Failed to set duty cycle: %s", esp_err_to_name(ret));
    return ret;
  }
  // Chờ trong khoảng thời gian đã chỉ định
  vTaskDelay(pdMS_TO_TICKS(duration_ms));
  return buzzer_stop();
}

esp_err_t buzzer_stop(void) {
  if (!buzzer_initialized) {
    return ESP_ERR_INVALID_STATE;
  }
  // Tắt buzzer bằng cách đặt chu kỳ nhiệm vụ về 0
  esp_err_t ret = comm_pwm_set_duty_cycle(s_buzzer_pwm_channel, 0);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Failed to stop buzzer: %s", esp_err_to_name(ret));
    return ret;
  }
  ESP_LOGD(TAG, "Buzzer stopped");
  return ESP_OK;
}

esp_err_t buzzer_deinit(void) {
  if (!buzzer_initialized) {
    ESP_LOGW(TAG, "Buzzer is not initialized");
    return ESP_OK;
  }
  // Dừng và giải phóng tài nguyên kênh PWM
  esp_err_t ret = comm_pwm_deinit(s_buzzer_pwm_channel);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Failed to de-initialize buzzer: %s", esp_err_to_name(ret));
    return ret;
  }
  buzzer_initialized = false;
  ESP_LOGI(TAG, "Buzzer de-initialized successfully");
  return ESP_OK;
}
