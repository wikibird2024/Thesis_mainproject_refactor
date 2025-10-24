/**
 * @file event_handler.c
 * @brief Central event handling for the Fall Detection System.
 *
 * This component acts as a pure event router. It receives events from
 * a queue and updates the central data manager without containing any
 * application-specific logic like alerts or notifications.
 */

#include "event_handler.h"
#include "data_manager.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "EVENT_HANDLER";

static QueueHandle_t s_event_queue_handle = NULL;
static TaskHandle_t s_event_handler_task_handle = NULL;

/**
 * @brief The main event handling task that processes events from the queue.
 */
static void event_handler_task(void *param) {
  system_event_t event;
  ESP_LOGI(TAG, "Event handler task started");

  while (1) {
    if (xQueueReceive(s_event_queue_handle, &event, portMAX_DELAY)) {
      ESP_LOGI(TAG, "Received event: %d. Processing...", event);
      switch (event) {
      case EVENT_FALL_DETECTED:
        // Just update the status in the data manager
        data_manager_set_fall_status(true);
        ESP_LOGI(TAG, "Fall status updated in Data Manager.");
        break;
      case EVENT_WIFI_CONNECTED:
        data_manager_set_wifi_status(true);
        ESP_LOGI(TAG, "WiFi status updated in Data Manager.");
        break;
      case EVENT_MQTT_CONNECTED:
        data_manager_set_mqtt_status(true);
        ESP_LOGI(TAG, "MQTT status updated in Data Manager.");
        break;
      default:
        ESP_LOGW(TAG, "Received unhandled event: %d. Ignored.", event);
        break;
      }
    }
  }
}

esp_err_t event_handler_init(void) {
  if (s_event_queue_handle != NULL || s_event_handler_task_handle != NULL) {
    ESP_LOGW(TAG, "Event handler already initialized");
    return ESP_ERR_INVALID_STATE;
  }

  s_event_queue_handle =
      xQueueCreate(CONFIG_EVENT_HANDLER_QUEUE_LENGTH, sizeof(system_event_t));
  if (s_event_queue_handle == NULL) {
    ESP_LOGE(TAG, "Failed to create event queue");
    return ESP_FAIL;
  }

  BaseType_t result = xTaskCreate(event_handler_task, "event_handler_task",
                                  CONFIG_EVENT_HANDLER_TASK_STACK_SIZE, NULL,
                                  CONFIG_EVENT_HANDLER_TASK_PRIORITY,
                                  &s_event_handler_task_handle);

  if (result != pdPASS) {
    ESP_LOGE(TAG, "Failed to create event handler task");
    vQueueDelete(s_event_queue_handle);
    s_event_queue_handle = NULL;
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "Event handler initialized successfully");
  return ESP_OK;
}

esp_err_t event_handler_deinit(void) {
  if (s_event_handler_task_handle != NULL) {
    vTaskDelete(s_event_handler_task_handle);
    s_event_handler_task_handle = NULL;
  }
  if (s_event_queue_handle != NULL) {
    vQueueDelete(s_event_queue_handle);
    s_event_queue_handle = NULL;
  }
  ESP_LOGI(TAG, "Event handler deinitialized");
  return ESP_OK;
}

esp_err_t event_handler_send_event(system_event_t event) {
  if (s_event_queue_handle == NULL) {
    ESP_LOGE(TAG, "Event handler not initialized");
    return ESP_ERR_INVALID_STATE;
  }

  BaseType_t ret =
      xQueueSend(s_event_queue_handle, &event,
                 pdMS_TO_TICKS(CONFIG_EVENT_HANDLER_QUEUE_TIMEOUT_MS));
  if (ret != pdPASS) {
    ESP_LOGE(TAG, "Failed to send event to queue. Queue full?");
    return ESP_FAIL;
  }
  ESP_LOGI(TAG, "Event %d sent to queue successfully.", event);
  return ESP_OK;
}
