/**
 * @file app_main.c
 * @brief System Orchestrator for the ESP32 Fall Detection System.
 * * Architecture: Event-Driven using FreeRTOS Queues.
 * - Detection Task: Monitors MPU6050 sensor and confirms fall patterns.
 * - Dispatcher Task: Listens for fall events, triggers local alarms, and
 * coordinates GPS/SMS.
 */

#include "app_main.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// --- Component Headers ---
#include "alert_coordinator.h"
#include "buzzer.h"
#include "device_state.h"
#include "event_bus.h"
#include "fall_logic.h"
#include "json_payload.h"
#include "led_indicator.h"
#include "mpu6050.h"
#include "nvs_flash.h"
#include "sim4g_gps.h"
#include "cloud_mqtt.h"
#include "wifi_link.h"

static const char *TAG = "APP_MAIN";

// --- Event Definitions ---
#define FALL_ALERT_QUEUE_SIZE 5
static QueueHandle_t s_fall_alert_queue = NULL;

typedef struct {
  uint64_t timestamp_us;
} fall_event_t;

static fall_logic_state_t s_fall_state = FALL_LOGIC_STATE_NORMAL;

// -----------------------------------------------------------------------------
// GPS Alert Wrapper (Callback from SIM4G Component)
// -----------------------------------------------------------------------------
static void sim4g_gps_alert_wrapper(const gps_location_t *gps_data) {
  ESP_LOGI(TAG, "GPS data callback received. Forwarding to Alert Coordinator.");

  /* Trigger coordinator to send SMS and MQTT with current coordinates */
  alert_coordinator_trigger_fall_alert(gps_data);
}

// -----------------------------------------------------------------------------
// ALERT DISPATCHER TASK: Handles reactions when a fall event occurs
// -----------------------------------------------------------------------------
static void alert_dispatch_task(void *arg) {
  fall_event_t event;
  ESP_LOGI(TAG, "Alert Dispatcher Task started.");

  while (1) {
    /* Task blocks indefinitely until an event is received in the queue */
    if (xQueueReceive(s_fall_alert_queue, &event, portMAX_DELAY) == pdPASS) {
      ESP_LOGE(TAG, "!!! FALL EVENT DETECTED at %llu us !!!",
               event.timestamp_us);

      /* 1. Instant Local Response */
      buzzer_activate();
      led_indicator_set_mode(LED_MODE_BLINK_ALERT);
      device_state_set_fall_detected(true);

      /* 2. Remote Alert Coordination */
      ESP_LOGI(TAG, "Requesting GPS location for remote alert...");
      esp_err_t err = sim4g_gps_request_location(sim4g_gps_alert_wrapper);

      if (err != ESP_OK) {
        ESP_LOGW(TAG, "GPS request failed (%s). Triggering fallback alert.",
                 esp_err_to_name(err));
        /* Fallback: Send immediate alert even without fresh coordinates */
        alert_coordinator_trigger_fall_alert(NULL);
      }
    }
  }
}

// -----------------------------------------------------------------------------
// FALL DETECTION TASK: Monitors MPU6050 and Fall Logic
// -----------------------------------------------------------------------------
static void fall_detect_task(void *arg) {
  imu_sample_t sensor_data;
  fall_event_t fall_event;
  ESP_LOGI(TAG, "Fall Detection Task started.");

  while (1) {
    if (mpu6050_read_data(&sensor_data) == ESP_OK) {
      fall_logic_state_t new_state =
          fall_logic_check(&sensor_data, s_fall_state);

      if (new_state != s_fall_state) {
        s_fall_state = new_state;
      }

      /* If the FSM confirms a fall */
      if (s_fall_state == FALL_LOGIC_STATE_CONFIRMED) {
        ESP_LOGW(TAG, "Fall pattern confirmed. Notifying Dispatcher.");

        fall_event.timestamp_us = esp_timer_get_time();
        xQueueSend(s_fall_alert_queue, &fall_event, 0);

        /* Reset state to normal to prepare for next monitoring cycle */
        s_fall_state = FALL_LOGIC_STATE_NORMAL;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(CONFIG_APP_FALL_DETECT_INTERVAL_MS));
  }
}

// -----------------------------------------------------------------------------
// MQTT STATUS TASK: Periodic Heartbeat / Telemetry
// -----------------------------------------------------------------------------
static void mqtt_status_task(void *arg) {
  ESP_LOGI(TAG, "MQTT Telemetry Task started.");
  while (1) {
    vTaskDelay(pdMS_TO_TICKS(CONFIG_APP_MQTT_STATUS_PUBLISH_MS));

    char *status_json = json_payload_create_status();
    if (status_json) {
      cloud_mqtt_publish_status(status_json);
      free(status_json); /* Free memory allocated by cJSON wrapper */
    }
  }
}

// -----------------------------------------------------------------------------
// SYSTEM INITIALIZATION
// -----------------------------------------------------------------------------
static esp_err_t init_components(void) {
  esp_err_t ret;

  /* 1. NVS Flash Initialization */
  ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
      ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  ESP_ERROR_CHECK(ret);

  /* 2. Core Communication Queues */
  s_fall_alert_queue =
      xQueueCreate(FALL_ALERT_QUEUE_SIZE, sizeof(fall_event_t));
  if (!s_fall_alert_queue)
    return ESP_ERR_NO_MEM;

  /* 3. Connectivity and Managers */
  ESP_ERROR_CHECK(device_state_init());
  ESP_ERROR_CHECK(event_bus_init());
  ESP_ERROR_CHECK(wifi_link_connect_sta(pdMS_TO_TICKS(10000)));
  ESP_ERROR_CHECK(cloud_mqtt_init());

  /* 4. Sensors and Actuators */
  ESP_ERROR_CHECK(buzzer_init());
  ESP_ERROR_CHECK(led_indicator_init());
  ESP_ERROR_CHECK(mpu6050_init());
  ESP_ERROR_CHECK(sim4g_gps_init());

  /* Default Configurations */
  device_state_set_phone_number(CONFIG_APP_ALERT_PHONE_NUMBER);

  return ESP_OK;
}

esp_err_t app_system_init(void) {
  ESP_LOGI(TAG, "System Bootstrapping...");
  return init_components();
}

void app_start_application(void) {
  ESP_LOGI(TAG, "Spawning Application Tasks...");

  /* Dispatcher Task: Higher priority to ensure immediate alarm trigger */
  xTaskCreate(alert_dispatch_task, "alert_dispatch", 4096, NULL,
              CONFIG_APP_FALL_DETECT_TASK_PRIORITY + 1, NULL);

  /* Detection Task: Standard monitoring priority */
  xTaskCreate(fall_detect_task, "fall_detect", 4096, NULL,
              CONFIG_APP_FALL_DETECT_TASK_PRIORITY, NULL);

  /* Telemetry Task: Lower priority for background status updates */
  xTaskCreate(mqtt_status_task, "mqtt_status", 4096, NULL,
              CONFIG_APP_MQTT_STATUS_TASK_PRIORITY, NULL);
}
