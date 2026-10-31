#include "comm_gpio.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <limits.h>

static const char *TAG = "COMM_GPIO";

// Mảng tĩnh để theo dõi trạng thái khởi tạo của từng chân GPIO
static bool s_is_gpio_initialized[GPIO_NUM_MAX] = {false};

/**
 * @brief Common GPIO configuration function.
 */
static esp_err_t gpio_config_common(int gpio_pin, gpio_mode_t mode) {
  if (gpio_pin < 0 || gpio_pin >= GPIO_NUM_MAX) {
    ESP_LOGE(TAG, "Invalid GPIO pin: %d", gpio_pin);
    return ESP_ERR_INVALID_ARG;
  }

  if (s_is_gpio_initialized[gpio_pin]) {
    ESP_LOGW(TAG, "GPIO %d is already initialized.", gpio_pin);
    return ESP_OK;
  }

  gpio_config_t io_conf = {
      .pin_bit_mask = (1ULL << gpio_pin),
      .mode = mode,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  esp_err_t ret = gpio_config(&io_conf);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "GPIO config failed for pin %d: %s", gpio_pin,
             esp_err_to_name(ret));
    return ret;
  }

  s_is_gpio_initialized[gpio_pin] = true;
  ESP_LOGI(TAG, "GPIO %d initialized as mode %d.", gpio_pin, mode);
  return ESP_OK;
}

esp_err_t comm_gpio_set_output(int gpio_pin) {
  return gpio_config_common(gpio_pin, GPIO_MODE_OUTPUT);
}

esp_err_t comm_gpio_set_input(int gpio_pin) {
  return gpio_config_common(gpio_pin, GPIO_MODE_INPUT);
}

void comm_gpio_set_level(int gpio_pin, uint32_t level) {
  if (gpio_pin < 0 || gpio_pin >= GPIO_NUM_MAX) {
    ESP_LOGE(TAG, "Invalid GPIO pin: %d", gpio_pin);
    return;
  }
  gpio_set_level(gpio_pin, level);
}

void comm_gpio_deinit(int gpio_pin) {
  if (gpio_pin < 0 || gpio_pin >= GPIO_NUM_MAX) {
    ESP_LOGE(TAG, "Invalid GPIO pin: %d", gpio_pin);
    return;
  }

  if (!s_is_gpio_initialized[gpio_pin]) {
    return; // Pin was not initialized, nothing to do.
  }

  gpio_reset_pin(gpio_pin);
  s_is_gpio_initialized[gpio_pin] = false;
  ESP_LOGI(TAG, "GPIO %d deinitialized.", gpio_pin);
}
