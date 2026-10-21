/**
 * @file app_main.c
 * @brief System Orchestrator for the ESP32 Fall Detection System.
 * * Architecture: Event-Driven using FreeRTOS Queues.
 * - Detection Task: Monitors MPU6050 sensor and confirms fall patterns.
 * - Dispatcher Task: Listens for fall events, triggers local alarms, and
 * coordinates GPS/SMS.
 */

#include "app_main.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// --- Component Headers ---
#include "alert_coordinator.h"
#include "buzzer.h"
#include "data_manager.h"
#include "event_handler.h"
#include "fall_logic.h"
#include "json_wrapper.h"
#include "led_indicator.h"
#include "mpu6050.h"
#include "nvs_flash.h"
#include "ota_update.h"
#include "sim4g_at.h"
#include "sim4g_gps.h"
#include "user_mqtt.h"
#include "wifi_connect.h"

static const char *TAG = "APP_MAIN";

// --- Event Definitions ---
#define FALL_ALERT_QUEUE_SIZE 5
static QueueHandle_t g_fall_alert_queue = NULL;

typedef struct {
  uint64_t timestamp_us;
} fall_event_t;

static fall_logic_state_t s_fall_state = FALL_LOGIC_STATE_NORMAL;

// -----------------------------------------------------------------------------
// GPS Alert Wrapper (Callback from SIM4G Component)
// -----------------------------------------------------------------------------
static void sim4g_gps_alert_wrapper(const gps_data_t *gps_data) {
  ESP_LOGI(TAG, "GPS data callback received. Forwarding to Alert Coordinator.");

  /* Trigger coordinator to send SMS and MQTT with current coordinates */
  alert_coordinator_trigger_fall_alert(gps_data);
}

// -----------------------------------------------------------------------------
// ALERT DISPATCHER TASK: Handles reactions when a fall event occurs
// -----------------------------------------------------------------------------
static void alert_dispatcher_task(void *param) {
  fall_event_t event;
  ESP_LOGI(TAG, "Alert Dispatcher Task started.");

  while (1) {
    /* Task blocks indefinitely until an event is received in the queue */
    if (xQueueReceive(g_fall_alert_queue, &event, portMAX_DELAY) == pdPASS) {
      ESP_LOGE(TAG, "!!! FALL EVENT DETECTED at %llu us !!!",
               event.timestamp_us);

      /* 1. Instant Local Response */
      buzzer_activate();
      led_indicator_set_mode(LED_MODE_BLINK_ALERT);
      data_manager_set_fall_status(true);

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
static void fall_detection_coordinator_task(void *param) {
  sensor_data_t sensor_data;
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
        xQueueSend(g_fall_alert_queue, &fall_event, 0);

        /* Reset state to normal to prepare for next monitoring cycle */
        s_fall_state = FALL_LOGIC_STATE_NORMAL;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(CONFIG_FALL_LOGIC_CHECK_INTERVAL_MS));
  }
}

// -----------------------------------------------------------------------------
// MQTT STATUS TASK: Periodic Heartbeat / Telemetry
// -----------------------------------------------------------------------------
static void mqtt_status_publisher_task(void *param) {
  ESP_LOGI(TAG, "MQTT Telemetry Task started.");
  while (1) {
    vTaskDelay(pdMS_TO_TICKS(CONFIG_MQTT_STATUS_PUBLISH_MS));

    char *json_payload = json_wrapper_create_status_payload();
    if (json_payload) {
      user_mqtt_publish_status(json_payload);
      free(json_payload); /* Free memory allocated by cJSON wrapper */
    }
  }
}

// -----------------------------------------------------------------------------
// FIRMWARE UPDATE: MQTT command -> download, self-test after the reboot
// -----------------------------------------------------------------------------
static void ota_failed_handler(esp_err_t reason) {
  char message[96];
  snprintf(message, sizeof(message), "{\"ota\":\"failed\",\"reason\":\"%s\"}",
           esp_err_to_name(reason));
  user_mqtt_publish_status(message);
}

/* Payload is the image URL. Runs in the MQTT task: only starts the download. */
static void ota_command_handler(const char *payload, int payload_len) {
  char url[256];
  if (payload_len <= 0 || payload_len >= (int)sizeof(url)) {
    ESP_LOGE(TAG, "OTA command ignored: bad URL length %d", payload_len);
    return;
  }
  memcpy(url, payload, payload_len);
  url[payload_len] = '\0';

  esp_err_t err = ota_update_start(url, ota_failed_handler);
  if (err != ESP_OK) {
    ota_failed_handler(err);
  }
}

/* Fast checks on parts only this function uses yet (no task is running). */
static bool self_test_local_hardware(void) {
#if CONFIG_APP_SELF_TEST_FORCE_FAIL
  ESP_LOGW(TAG, "Self-test forced to fail (test build).");
  return false;
#endif
  sensor_data_t sensor_data;
  if (mpu6050_read_data(&sensor_data) != ESP_OK) {
    ESP_LOGE(TAG, "Self-test: MPU6050 read failed.");
    return false;
  }
  return true;
}

/* Slow checks: 4G module answers and MQTT connects, within the time limit. */
static void self_test_task(void *param) {
  const int64_t deadline_us =
      esp_timer_get_time() + (int64_t)CONFIG_APP_SELF_TEST_TIMEOUT_MS * 1000;
  bool is_sim_ok = false;
  bool is_mqtt_ok = false;
  char response[64];

  while (!(is_sim_ok && is_mqtt_ok) && esp_timer_get_time() < deadline_us) {
    if (!is_sim_ok) {
      is_sim_ok = sim4g_at_send_by_id(SIM4G_AT_CMD_TEST_ID, response,
                                      sizeof(response), 0) == ESP_OK;
    }
    is_mqtt_ok = data_manager_get_mqtt_status();
    vTaskDelay(pdMS_TO_TICKS(1000));
  }

  if (is_sim_ok && is_mqtt_ok) {
    ota_update_confirm_app();
    char message[64];
    snprintf(message, sizeof(message), "{\"ota\":\"running\",\"version\":\"%s\"}",
             esp_app_get_description()->version);
    user_mqtt_publish_status(message);
  } else {
    ESP_LOGE(TAG, "Self-test failed: 4G module %s, MQTT %s.",
             is_sim_ok ? "ok" : "no answer", is_mqtt_ok ? "ok" : "not connected");
    ota_update_reject_app();
  }
  vTaskDelete(NULL);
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
  g_fall_alert_queue =
      xQueueCreate(FALL_ALERT_QUEUE_SIZE, sizeof(fall_event_t));
  if (!g_fall_alert_queue)
    return ESP_ERR_NO_MEM;

  /* 3. Connectivity and Managers */
  ESP_ERROR_CHECK(data_manager_init());
  ESP_ERROR_CHECK(event_handler_init());
  ESP_ERROR_CHECK(wifi_connect_sta(pdMS_TO_TICKS(10000)));
  ESP_ERROR_CHECK(user_mqtt_init());

  /* 4. Sensors and Actuators */
  ESP_ERROR_CHECK(buzzer_init());
  ESP_ERROR_CHECK(led_indicator_init());
  ESP_ERROR_CHECK(mpu6050_init());
  ESP_ERROR_CHECK(sim4g_gps_init());

  /* Default Configurations */
  data_manager_set_phone_number(CONFIG_SIM4G_DEFAULT_PHONE);
  user_mqtt_set_ota_command_callback(ota_command_handler);

  return ESP_OK;
}

esp_err_t app_system_init(void) {
  ESP_LOGI(TAG, "System Bootstrapping...");
  return init_components();
}

void app_start_application(void) {
  /* First boot after an update: test it, or go back to the previous app */
  const bool is_new_app = ota_update_is_app_pending();
  if (is_new_app && !self_test_local_hardware()) {
    ota_update_reject_app();
  }

  ESP_LOGI(TAG, "Spawning Application Tasks...");

  /* Dispatcher Task: Higher priority to ensure immediate alarm trigger */
  xTaskCreate(alert_dispatcher_task, "AlertDisp", 4096, NULL,
              CONFIG_FALL_LOGIC_TASK_PRIORITY + 1, NULL);

  /* Detection Task: Standard monitoring priority */
  xTaskCreate(fall_detection_coordinator_task, "FallDet", 4096, NULL,
              CONFIG_FALL_LOGIC_TASK_PRIORITY, NULL);

  /* Telemetry Task: Lower priority for background status updates */
  xTaskCreate(mqtt_status_publisher_task, "MqttPub", 4096, NULL,
              CONFIG_MQTT_STATUS_TASK_PRIORITY, NULL);

  /* Confirms or rejects the new app after its slow checks */
  if (is_new_app) {
    xTaskCreate(self_test_task, "SelfTest", 4096, NULL,
                CONFIG_MQTT_STATUS_TASK_PRIORITY, NULL);
  }
}
