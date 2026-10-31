
#include "fall_logic.h"
#include "device_state_types.h"
#include "esp_log.h"
#include "esp_timer.h" // Use esp_timer instead of FreeRTOS timers
#include <math.h>

// Constants from sdkconfig
#define LOW_G_THRESHOLD ((float)CONFIG_FALL_LOGIC_LOW_G_THRESHOLD_MG / 1000.0f)
#define HIGH_G_THRESHOLD ((float)CONFIG_FALL_LOGIC_HIGH_G_THRESHOLD_MG / 1000.0f)

static const char *TAG = "FALL_LOGIC";

static float get_total_accel_magnitude(const imu_sample_t *data) {
  return sqrtf(data->accel_x * data->accel_x + data->accel_y * data->accel_y +
               data->accel_z * data->accel_z);
}

fall_logic_state_t fall_logic_check(const imu_sample_t *data,
                                    fall_logic_state_t current_state) {
  if (data == NULL) {
    ESP_LOGE(TAG, "Null sensor data pointer");
    return current_state;
  }

  float total_accel = get_total_accel_magnitude(data);

  // Validate sensor data before processing
  if (total_accel > 8.0f || total_accel < 0.1f) {
    ESP_LOGW(TAG, "Invalid sensor reading: %.2f g. Ignoring.", total_accel);
    return current_state;
  }

  // State machine logic
  switch (current_state) {
  case FALL_LOGIC_STATE_NORMAL:
    if (total_accel < LOW_G_THRESHOLD) {
      ESP_LOGI(TAG, "Transition to LOW_G state. Accel: %.2f g", total_accel);
      return FALL_LOGIC_STATE_LOW_G;
    }
    break;

  case FALL_LOGIC_STATE_LOW_G:
    if (total_accel > HIGH_G_THRESHOLD) {
      ESP_LOGW(TAG, "Transition to HIGH_G state. Impact detected: %.2f g",
               total_accel);
      return FALL_LOGIC_STATE_HIGH_G;
    } else if (total_accel >= LOW_G_THRESHOLD) {
      ESP_LOGI(TAG, "Low-G condition ended prematurely. Back to NORMAL.");
      return FALL_LOGIC_STATE_NORMAL;
    }
    // Thời gian duy trì trạng thái LOW_G sẽ được xử lý ở ngoài
    break;

  case FALL_LOGIC_STATE_HIGH_G:
    if (total_accel < HIGH_G_THRESHOLD) {
      ESP_LOGW(TAG, "High-G condition ended. Accel: %.2f g", total_accel);
      return FALL_LOGIC_STATE_NO_MOTION;
    }
    break;

  case FALL_LOGIC_STATE_NO_MOTION:
    // Check for a stable posture (acceleration close to 1g)
    if (total_accel >= 0.8f && total_accel <= 1.2f) {
      // Thời gian duy trì trạng thái NO_MOTION sẽ được xử lý ở ngoài
      return FALL_LOGIC_STATE_CONFIRMED;
    } else {
      // Movement detected, not a stable posture
      ESP_LOGI(TAG, "Movement detected (%.2f g). Back to NORMAL.", total_accel);
      return FALL_LOGIC_STATE_NORMAL;
    }
    break;

  case FALL_LOGIC_STATE_CONFIRMED:
    // Fall confirmed. The calling component will take action and reset.
    break;
  }

  return current_state;
}

esp_err_t fall_logic_init(void) {
  ESP_LOGI(TAG, "Fall logic initialized. Ready to process sensor data.");
  return ESP_OK;
}
