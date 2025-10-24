#include "comm_pwm.h"
#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "COMM_PWM";

// Bỏ các macro kênh và timer tĩnh để hỗ trợ nhiều kênh hơn
#define PWM_MODE LEDC_LOW_SPEED_MODE
#define PWM_RESOLUTION LEDC_TIMER_13_BIT
#define PWM_MAX_DUTY (8191)

// Một cấu trúc để lưu trữ thông tin về từng kênh PWM đã được khởi tạo
typedef struct {
  int gpio_num;
  ledc_channel_t channel;
  bool initialized;
} pwm_channel_info_t;

// Mảng để theo dõi trạng thái của các kênh PWM
// Giả sử sử dụng 8 kênh (từ 0 đến 7)
static pwm_channel_info_t s_pwm_channels[LEDC_CHANNEL_MAX];
static int s_next_available_channel = 0;

esp_err_t comm_pwm_init(int pin, int freq, ledc_channel_t *channel_out) {
  if (s_next_available_channel >= LEDC_CHANNEL_MAX) {
    ESP_LOGE(TAG, "No more LEDC channels available.");
    return ESP_FAIL;
  }

  // Gán một kênh và timer mới cho pin đã cho
  ledc_channel_t channel = s_next_available_channel;
  ledc_timer_t timer = LEDC_TIMER_0; // Giả sử chỉ sử dụng một timer

  // 1. Cấu hình Timer (chỉ cần làm một lần)
  if (s_next_available_channel == 0) {
    ledc_timer_config_t ledc_timer = {.speed_mode = PWM_MODE,
                                      .timer_num = timer,
                                      .duty_resolution = PWM_RESOLUTION,
                                      .freq_hz = freq,
                                      .clk_cfg = LEDC_AUTO_CLK};
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
  }

  // 2. Cấu hình Kênh (cho mỗi pin)
  ledc_channel_config_t ledc_channel = {.speed_mode = PWM_MODE,
                                        .channel = channel,
                                        .timer_sel = timer,
                                        .intr_type = LEDC_INTR_DISABLE,
                                        .gpio_num = pin,
                                        .duty = 0,
                                        .hpoint = 0};
  ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

  // Lưu thông tin kênh đã khởi tạo
  s_pwm_channels[channel].gpio_num = pin;
  s_pwm_channels[channel].channel = channel;
  s_pwm_channels[channel].initialized = true;

  // Trả về kênh đã được gán cho component gọi hàm
  if (channel_out) {
    *channel_out = channel;
  }
  s_next_available_channel++;

  ESP_LOGI(TAG, "PWM initialized on pin %d with frequency %d Hz on channel %d",
           pin, freq, channel);
  return ESP_OK;
}

esp_err_t comm_pwm_set_duty_cycle(ledc_channel_t channel, int duty_percent) {
  if (channel >= LEDC_CHANNEL_MAX || !s_pwm_channels[channel].initialized) {
    ESP_LOGE(TAG, "PWM channel %d is not initialized.", channel);
    return ESP_ERR_INVALID_STATE;
  }
  if (duty_percent < 0 || duty_percent > 100) {
    return ESP_ERR_INVALID_ARG;
  }

  uint32_t duty_val = (duty_percent * PWM_MAX_DUTY) / 100;

  ESP_ERROR_CHECK(ledc_set_duty(PWM_MODE, channel, duty_val));
  ESP_ERROR_CHECK(ledc_update_duty(PWM_MODE, channel));

  ESP_LOGD(TAG, "PWM channel %d duty set to %d%% (raw: %lu)", channel,
           duty_percent, duty_val);
  return ESP_OK;
}

esp_err_t comm_pwm_stop(ledc_channel_t channel) {
  if (channel >= LEDC_CHANNEL_MAX || !s_pwm_channels[channel].initialized) {
    return ESP_ERR_INVALID_STATE;
  }
  ESP_ERROR_CHECK(ledc_stop(PWM_MODE, channel, 0));
  ESP_LOGD(TAG, "PWM channel %d stopped", channel);
  return ESP_OK;
}

esp_err_t comm_pwm_deinit(ledc_channel_t channel) {
  if (channel >= LEDC_CHANNEL_MAX || !s_pwm_channels[channel].initialized) {
    ESP_LOGW(TAG, "PWM channel %d is not initialized", channel);
    return ESP_OK;
  }

  ESP_ERROR_CHECK(ledc_stop(PWM_MODE, channel, 0));
  s_pwm_channels[channel].initialized = false;
  ESP_LOGI(TAG, "PWM channel %d de-initialized successfully", channel);
  return ESP_OK;
}
