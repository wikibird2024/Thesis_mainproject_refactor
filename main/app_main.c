/**
 * @file app_main.c
 * @brief System orchestrator and startup coordinator for the ESP32 Fall
 * Detection System. Refactored to use Event-Driven Architecture.
 */

#include "app_main.h"
#include "esp_log.h"
#include "esp_timer.h" // Thêm thư viện để sử dụng esp_timer_get_time()
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// ──────────────────────────────────────────────
// Component headers
// ──────────────────────────────────────────────
#include "alert_coordinator.h"
#include "buzzer.h"
#include "data_manager.h"
#include "event_handler.h"
#include "fall_logic.h"
#include "json_wrapper.h"
#include "led_indicator.h"
#include "mpu6050.h"
#include "nvs_flash.h"
#include "sim4g_gps.h"
#include "user_mqtt.h"
#include "wifi_connect.h"

static const char *TAG = "APP_MAIN";

// ──────────────────────────────────────────────
// Event Queue Definition
// ──────────────────────────────────────────────
// Dùng Queue để truyền tín hiệu ngã
#define FALL_ALERT_QUEUE_SIZE 5
static QueueHandle_t g_fall_alert_queue = NULL; // Khởi tạo bằng NULL

// Định nghĩa sự kiện ngã (có thể thêm dữ liệu thời gian/vị trí thô)
typedef struct {
  uint64_t timestamp_us; // Kiểu dữ liệu phù hợp với esp_timer_get_time()
} fall_event_t;

// ──────────────────────────────────────────────
// Fall detection state
// ──────────────────────────────────────────────
static fall_logic_state_t s_fall_state = FALL_LOGIC_STATE_NORMAL;

// ──────────────────────────────────────────────
// GPS alert wrapper (Callback từ Task SIM4G)
// ──────────────────────────────────────────────
static void sim4g_gps_alert_wrapper(const gps_data_t *gps_data) {
  ESP_LOGI(TAG, "-> [CALLBACK] GPS data received. Calling alert coordinator.");

  if (gps_data) {
    ESP_LOGI(TAG,
             "GPS data received for fall alert: lat=%.6f, lon=%.6f, fix=%s",
             gps_data->latitude, gps_data->longitude,
             gps_data->has_gps_fix ? "YES" : "NO");
  } else {
    ESP_LOGW(TAG, "GPS data is NULL (Possible SIM4G Task timeout or error).");
  }

  ESP_LOGI(TAG,
           "-> [CALLBACK] Calling alert_coordinator_trigger_fall_alert...");

  // Gọi hàm điều phối cảnh báo. Hàm này sẽ gọi SMS, MQTT và reset trạng thái
  // local.
  alert_coordinator_trigger_fall_alert(gps_data);

  ESP_LOGI(TAG, "<- [CALLBACK] Alert coordinator finished.");
}

// ──────────────────────────────────────────────
// ALERT DISPATCHER TASK (Xử lý các hành động I/O phức tạp)
// ──────────────────────────────────────────────
static void alert_dispatcher_task(void *param) {
  ESP_LOGI(TAG, "Alert dispatcher task started.");
  fall_event_t event;

  while (1) {
    // Đợi tín hiệu ngã vô thời hạn
    if (xQueueReceive(g_fall_alert_queue, &event, portMAX_DELAY) == pdPASS) {
      ESP_LOGE(TAG,
               "FALL EVENT RECEIVED (T=%llu). Initiating multi-channel alert.",
               event.timestamp_us);

      // 1. KÍCH HOẠT CẢNH BÁO CỤC BỘ (Kiểm tra kết quả API)

      ESP_LOGI(TAG, "-> [DISPATCHER] Activating local indicators.");

      // 🎯 API CHECK: Kiểm tra kết quả I/O để Task không bị crash
      if (buzzer_activate() != ESP_OK) {
        ESP_LOGE(TAG, "Alert: Buzzer activation failed. Check component init.");
      }
      if (led_indicator_set_mode(LED_MODE_BLINK_ALERT) != ESP_OK) {
        ESP_LOGE(TAG, "Alert: LED activation failed. Check component init.");
      }
      // data_manager_set_fall_status(true) thường không trả về lỗi
      data_manager_set_fall_status(true);

      // 2. KÍCH HOẠT CẢNH BÁO XA (GPS/SIM4G)
      ESP_LOGI(TAG,
               "-> [DISPATCHER] Requesting GPS location for remote alert.");

      // API CHECK: sim4g_gps_request_location sử dụng callback
      esp_err_t gps_err = sim4g_gps_request_location(sim4g_gps_alert_wrapper);

      if (gps_err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "GPS request failed to queue (Err: %s). Calling alert fallback.",
            esp_err_to_name(gps_err));

        // Fallback: Gửi cảnh báo ngay lập tức nếu không queue được (dùng dữ
        // liệu GPS cũ/NULL)
        alert_coordinator_trigger_fall_alert(NULL);
      }
    }
  }
}

// ──────────────────────────────────────────────
// Fall detection task (Task đã được tách biệt, chỉ bắn sự kiện)
// ──────────────────────────────────────────────
static void fall_detection_coordinator_task(void *param) {
  ESP_LOGI(TAG, "Fall detection coordinator task started.");

  sensor_data_t sensor_data;
  fall_event_t fall_event;
  fall_logic_state_t new_state;

  while (1) {
    // API CHECK: Đảm bảo mpu6050_read_data() trả về ESP_OK
    if (mpu6050_read_data(&sensor_data) != ESP_OK) {
      ESP_LOGW(TAG, "Failed to read sensor data.");
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }

    new_state = fall_logic_check(&sensor_data, s_fall_state);

    if (new_state != s_fall_state) {
      ESP_LOGI(TAG, "Fall state transition: %d -> %d", s_fall_state, new_state);
      s_fall_state = new_state;
    }

    switch (s_fall_state) {
    case FALL_LOGIC_STATE_LOW_G:
    case FALL_LOGIC_STATE_NO_MOTION:
      if (new_state == FALL_LOGIC_STATE_CONFIRMED) {

        ESP_LOGE(TAG, "FALL CONFIRMED! Sending trigger to Alert Dispatcher.");

        // 1. CHỈ GỬI SỰ KIỆN QUA QUEUE (NON-BLOCKING)
        fall_event.timestamp_us = esp_timer_get_time(); // API an toàn

        // API CHECK: Kiểm tra Queue Send
        if (xQueueSend(g_fall_alert_queue, &fall_event, 0) != pdPASS) {
          ESP_LOGE(TAG, "CRITICAL: Failed to send fall event. Alert queue "
                        "might be full.");
        }

        // 2. NGAY LẬP TỨC: Reset trạng thái, hoàn thành trách nhiệm
        s_fall_state = FALL_LOGIC_STATE_NORMAL;
        ESP_LOGI(TAG, "Fall state reset to NORMAL.");
      }
      break;

    case FALL_LOGIC_STATE_NORMAL:
    default:
      break;
    }

    vTaskDelay(pdMS_TO_TICKS(CONFIG_FALL_LOGIC_CHECK_INTERVAL_MS));
  }
}

// ──────────────────────────────────────────────
// MQTT status publisher task (Giữ nguyên)
// ──────────────────────────────────────────────
static void mqtt_status_publisher_task(void *param) {
  ESP_LOGI(TAG, "MQTT status publisher task started.");

  const TickType_t publish_interval_ticks =
      pdMS_TO_TICKS(CONFIG_MQTT_STATUS_PUBLISH_MS);

  while (1) {
    vTaskDelay(publish_interval_ticks);

    char *json_payload = json_wrapper_create_status_payload();
    if (json_payload) {
      ESP_LOGD(TAG, "Publishing periodic status. Payload size: %d bytes",
               (int)strlen(json_payload));

      // API CHECK: user_mqtt_publish_status() trả về esp_err_t
      esp_err_t err = user_mqtt_publish_status(json_payload);

      if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to publish status (err: %s).",
                 esp_err_to_name(err));
      }

      free(json_payload);
    } else {
      ESP_LOGE(TAG, "Failed to create status payload (Memory/JSON error).");
    }
  }
}

// ──────────────────────────────────────────────
// Static helper: init all components
// ──────────────────────────────────────────────
static esp_err_t init_components(void) {
  esp_err_t ret;

  // NVS Flash
  ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
      ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  ESP_ERROR_CHECK(ret);

  // API CHECK: Khởi tạo Queue
  g_fall_alert_queue =
      xQueueCreate(FALL_ALERT_QUEUE_SIZE, sizeof(fall_event_t));
  if (!g_fall_alert_queue) {
    ESP_LOGE(TAG, "CRITICAL: Failed to create Fall Alert Queue!");
    return ESP_ERR_NO_MEM;
  }

  // Initialize core components
  ESP_LOGI(TAG, "Initializing Data and Event Managers...");
  ESP_ERROR_CHECK(data_manager_init());
  ESP_ERROR_CHECK(event_handler_init());

  ESP_LOGI(TAG, "Initializing Indicators and Connectivity...");
  // API CHECK: Đảm bảo các hàm init trả về ESP_OK
  ESP_ERROR_CHECK(buzzer_init());
  ESP_ERROR_CHECK(led_indicator_init());
  ESP_ERROR_CHECK(wifi_connect_sta(pdMS_TO_TICKS(10000)));
  ESP_ERROR_CHECK(user_mqtt_init());

  ESP_LOGI(TAG, "Initializing Sensors and Communication...");
  ESP_ERROR_CHECK(mpu6050_init());
  ESP_ERROR_CHECK(sim4g_gps_init());

  // API CHECK: data_manager_set_phone_number()
  data_manager_set_phone_number(CONFIG_SIM4G_DEFAULT_PHONE);

  return ESP_OK;
}

// ──────────────────────────────────────────────
// Public API: system init
// ──────────────────────────────────────────────
esp_err_t app_system_init(void) {
  ESP_LOGI(TAG, "System initialization started...");
  esp_err_t ret = init_components();
  if (ret == ESP_OK) {
    ESP_LOGI(TAG, "System initialization complete.");
  } else {
    ESP_LOGE(TAG, "System initialization failed.");
  }
  return ret;
}

// ──────────────────────────────────────────────
// Public API: start application tasks
// ──────────────────────────────────────────────
void app_start_application(void) {
  ESP_LOGI(TAG, "Creating application tasks...");

  // 1. Task Phát hiện Ngã
  if (xTaskCreate(fall_detection_coordinator_task, "FallCoord",
                  CONFIG_FALL_LOGIC_TASK_STACK_SIZE, NULL,
                  CONFIG_FALL_LOGIC_TASK_PRIORITY, NULL) != pdPASS) {
    ESP_LOGE(TAG, "Failed to create fall detection task");
  }

  // 2. Task Điều phối Cảnh báo MỚI (Ưu tiên cao hơn để phản hồi nhanh)
  if (xTaskCreate(alert_dispatcher_task, "AlertDispatch",
                  CONFIG_FALL_LOGIC_TASK_STACK_SIZE, NULL,
                  CONFIG_FALL_LOGIC_TASK_PRIORITY + 1, NULL) != pdPASS) {
    ESP_LOGE(TAG, "Failed to create alert dispatcher task");
  }

  // 3. Task MQTT Publisher
  if (xTaskCreate(mqtt_status_publisher_task, "MqttStatus",
                  CONFIG_MQTT_STATUS_TASK_STACK_SIZE, NULL,
                  CONFIG_MQTT_STATUS_TASK_PRIORITY, NULL) != pdPASS) {
    ESP_LOGE(TAG, "Failed to create MQTT status task");
  }
}
