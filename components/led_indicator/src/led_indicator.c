
/**
 * @file led_indicator.c
 * @brief Implementation of LED Indicator control with various blinking modes.
 */

#include "led_indicator.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

// Define task parameters from sdkconfig
#define LED_TASK_STACK_SIZE CONFIG_LED_INDICATOR_TASK_STACK_SIZE
#define LED_TASK_PRIORITY CONFIG_LED_INDICATOR_TASK_PRIORITY

// Blinking periods for existing modes
#define FAST_BLINK_PERIOD_MS 200
#define SLOW_BLINK_PERIOD_MS 1000
#define ERROR_BLINK_ON_MS 150
#define ERROR_BLINK_OFF_MS 150
#define ERROR_BLINK_PAUSE_MS 700

// New blinking periods for WARNING and ALERT modes
#define WARNING_BLINK_ON_MS 200
#define WARNING_BLINK_OFF_MS 200
#define ALERT_BLINK_PERIOD_MS 100

static const char *TAG = "LED_INDICATOR";

static TaskHandle_t s_led_task_handle = NULL;
static led_mode_t s_current_mode = LED_MODE_OFF;

static const int s_led_gpio = CONFIG_LED_INDICATOR_GPIO;
static const bool s_is_active_high = CONFIG_LED_INDICATOR_ACTIVE_HIGH;

static portMUX_TYPE s_led_mux = portMUX_INITIALIZER_UNLOCKED;

// Macro to simplify critical sections
#define LED_ENTER_CRITICAL() portENTER_CRITICAL(&s_led_mux)
#define LED_EXIT_CRITICAL() portEXIT_CRITICAL(&s_led_mux)

/**
 * @brief Internal: set the LED level using ESP-IDF GPIO driver.
 *
 * This function handles the active-high/active-low logic internally.
 *
 * @param on True to turn the LED on, false to turn it off.
 */
static inline void led_set(bool on) {
  gpio_set_level(s_led_gpio, s_is_active_high ? on : !on);
}

/**
 * @brief Internal: main LED control task.
 *
 * This task controls the LED's state based on the current mode.
 * It remains responsive by yielding or delaying as needed.
 *
 * @param arg Task parameter (unused).
 */
static void led_task(void *arg) {
  while (1) {
    led_mode_t mode;

    LED_ENTER_CRITICAL();
    mode = s_current_mode;
    LED_EXIT_CRITICAL();

    switch (mode) {
    case LED_MODE_OFF:
      led_set(false);
      vTaskDelay(1);
      break;

    case LED_MODE_ON:
      led_set(true);
      vTaskDelay(1);
      break;

    case LED_MODE_BLINK_FAST:
      led_set(true);
      vTaskDelay(pdMS_TO_TICKS(FAST_BLINK_PERIOD_MS / 2));
      led_set(false);
      vTaskDelay(pdMS_TO_TICKS(FAST_BLINK_PERIOD_MS / 2));
      break;

    case LED_MODE_BLINK_SLOW:
      led_set(true);
      vTaskDelay(pdMS_TO_TICKS(SLOW_BLINK_PERIOD_MS / 2));
      led_set(false);
      vTaskDelay(pdMS_TO_TICKS(SLOW_BLINK_PERIOD_MS / 2));
      break;

    case LED_MODE_BLINK_ERROR:
      for (int i = 0; i < 2; ++i) {
        led_set(true);
        vTaskDelay(pdMS_TO_TICKS(ERROR_BLINK_ON_MS));
        led_set(false);
        vTaskDelay(pdMS_TO_TICKS(ERROR_BLINK_OFF_MS));
      }
      vTaskDelay(pdMS_TO_TICKS(ERROR_BLINK_PAUSE_MS));
      break;

    case LED_MODE_BLINK_WARNING:
      led_set(true);
      vTaskDelay(pdMS_TO_TICKS(WARNING_BLINK_ON_MS));
      led_set(false);
      vTaskDelay(pdMS_TO_TICKS(WARNING_BLINK_OFF_MS));
      break;

    case LED_MODE_BLINK_ALERT:
      led_set(true);
      vTaskDelay(pdMS_TO_TICKS(ALERT_BLINK_PERIOD_MS / 2));
      led_set(false);
      vTaskDelay(pdMS_TO_TICKS(ALERT_BLINK_PERIOD_MS / 2));
      break;

    default:
      led_set(false);
      vTaskDelay(pdMS_TO_TICKS(500));
      break;
    }
  }
}

esp_err_t led_indicator_init(void) {
#if CONFIG_LED_INDICATOR_ENABLE
  if (s_led_task_handle != NULL) {
    ESP_LOGW(TAG, "LED already initialized.");
    return ESP_OK;
  }

  gpio_config_t io_conf = {
      .pin_bit_mask = (1ULL << s_led_gpio),
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  esp_err_t err = gpio_config(&io_conf);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "LED GPIO init failed: %s", esp_err_to_name(err));
    return err;
  }

  led_set(false);

  BaseType_t ret =
      xTaskCreate(led_task, "led", LED_TASK_STACK_SIZE, NULL,
                  LED_TASK_PRIORITY, &s_led_task_handle);

  if (ret != pdPASS) {
    ESP_LOGE(TAG, "Failed to create LED task");
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "LED initialized on GPIO %d, active_%s", s_led_gpio,
           s_is_active_high ? "HIGH" : "LOW");
#endif
  return ESP_OK;
}

esp_err_t led_indicator_set_mode(led_mode_t mode) {
  if (s_led_task_handle == NULL)
    return ESP_ERR_INVALID_STATE;

  if (mode < LED_MODE_OFF || mode > LED_MODE_BLINK_ALERT)
    return ESP_ERR_INVALID_ARG;

  LED_ENTER_CRITICAL();
  s_current_mode = mode;
  LED_EXIT_CRITICAL();

  return ESP_OK;
}

void led_indicator_deinit(void) {
  if (s_led_task_handle == NULL)
    return;

  gpio_reset_pin(s_led_gpio);
  vTaskDelete(s_led_task_handle);
  s_led_task_handle = NULL;
  ESP_LOGI(TAG, "LED deinitialized");
}
