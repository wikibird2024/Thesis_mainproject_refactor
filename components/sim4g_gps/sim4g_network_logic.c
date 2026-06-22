/**
 * @file sim4g_network_logic.c
 * @brief Logic xử lý mạng SIM/4G bằng Worker Task và Queue.
 */
#include "sim4g_network_logic.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_at_table.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *TAG = "SIM4G_NETWORK_LOGIC";

extern SemaphoreHandle_t s_at_port_mutex;

#define NETWORK_REQUEST_QUEUE_SIZE 10
#define NETWORK_TASK_STACK_SIZE 6144

typedef enum {
  REQ_TYPE_APN,
  REQ_TYPE_SMS,
} network_req_type_t;

typedef struct {
  network_req_type_t type;
  union {
    struct {
      char apn[64];
    } apn_req;

    struct {
      char phone_number[32];
      char message[160];
      sim4g_network_sms_callback_t callback;
    } sms_req;
  };
} network_request_t;

static QueueHandle_t s_network_request_queue = NULL;
static TaskHandle_t s_network_task_handle = NULL; // Thêm handle để quản lý task

static void network_logic_task(void *pvParameters);
static bool send_sms_internal(const char *phone_number, const char *message);

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------

esp_err_t sim4g_network_logic_init(void) {
  if (s_network_request_queue != NULL)
    return ESP_OK;

  s_network_request_queue =
      xQueueCreate(NETWORK_REQUEST_QUEUE_SIZE, sizeof(network_request_t));
  if (!s_network_request_queue) {
    ESP_LOGE(TAG, "Failed to create queue.");
    return ESP_FAIL;
  }

  BaseType_t result =
      xTaskCreate(network_logic_task, "network_logic_task",
                  NETWORK_TASK_STACK_SIZE, NULL, 5, &s_network_task_handle);
  if (result != pdPASS) {
    vQueueDelete(s_network_request_queue);
    s_network_request_queue = NULL;
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "Network logic initialized.");
  return ESP_OK;
}

/**
 * @brief GIẢI PHÓNG TÀI NGUYÊN
 */
esp_err_t sim4g_network_logic_deinit(void) {
  ESP_LOGD(TAG, "Deinitializing network logic...");

  if (s_network_task_handle != NULL) {
    vTaskDelete(s_network_task_handle);
    s_network_task_handle = NULL;
  }

  if (s_network_request_queue != NULL) {
    vQueueDelete(s_network_request_queue);
    s_network_request_queue = NULL;
  }

  ESP_LOGI(TAG, "Network logic deinitialized.");
  return ESP_OK;
}

esp_err_t sim4g_network_logic_configure_apn(const char *apn) {
  if (!s_network_request_queue)
    return ESP_ERR_INVALID_STATE;

  network_request_t request = {.type = REQ_TYPE_APN};
  strncpy(request.apn_req.apn, apn, sizeof(request.apn_req.apn) - 1);

  if (xQueueSend(s_network_request_queue, &request, pdMS_TO_TICKS(100)) !=
      pdPASS) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t sim4g_network_logic_send_sms(const char *phone_number,
                                       const char *message,
                                       sim4g_network_sms_callback_t callback) {
  if (!s_network_request_queue)
    return ESP_ERR_INVALID_STATE;

  network_request_t request = {.type = REQ_TYPE_SMS};
  strncpy(request.sms_req.phone_number, phone_number,
          sizeof(request.sms_req.phone_number) - 1);
  strncpy(request.sms_req.message, message,
          sizeof(request.sms_req.message) - 1);
  request.sms_req.callback = callback;

  if (xQueueSend(s_network_request_queue, &request, pdMS_TO_TICKS(100)) !=
      pdPASS) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

// -----------------------------------------------------------------------------
// Internal Logic
// -----------------------------------------------------------------------------

static bool send_sms_internal(const char *phone_number, const char *message) {
  const TickType_t mutex_timeout_ticks = pdMS_TO_TICKS(5000);

  if (xSemaphoreTake(s_at_port_mutex, mutex_timeout_ticks) != pdTRUE) {
    ESP_LOGE(TAG, "Failed to acquire AT Mutex.");
    return false;
  }

  bool success = false;
  char response[256];

  do {
    // 1. Set SMS text mode
    if (sim4g_at_send_by_id(SIM4G_AT_CMD_SMS_MODE_TEXT_ID, response,
                            sizeof(response), 0) != ESP_OK)
      break;

    // 2. CMGS Command
    char command[128];
    snprintf(command, sizeof(command), "AT+CMGS=\"%s\"\r\n", phone_number);
    uint32_t cmgs_timeout =
        sim4g_at_command_table[SIM4G_AT_CMD_SEND_SMS_PREFIX_ID].timeout_ms;

    if (sim4g_at_send_and_wait(command, response, sizeof(response),
                               cmgs_timeout) != ESP_OK)
      break;
    if (strstr(response, ">") == NULL)
      break;

    // 3. Send content + Ctrl+Z
    char full_message[200];
    snprintf(full_message, sizeof(full_message), "%s\x1A", message);
    uint32_t ctrlz_timeout =
        sim4g_at_command_table[SIM4G_AT_CMD_SMS_CTRL_Z_ID].timeout_ms;

    if (sim4g_at_send_and_wait(full_message, response, sizeof(response),
                               ctrlz_timeout) != ESP_OK)
      break;
    if (strstr(response, "+CMGS:") == NULL)
      break;

    success = true;
  } while (0);

  xSemaphoreGive(s_at_port_mutex);
  return success;
}

static void network_logic_task(void *pvParameters) {
  network_request_t request;
  while (1) {
    if (xQueueReceive(s_network_request_queue, &request, portMAX_DELAY) ==
        pdTRUE) {
      switch (request.type) {
      case REQ_TYPE_APN: {
        if (xSemaphoreTake(s_at_port_mutex, pdMS_TO_TICKS(5000)) == pdTRUE) {
          char command[128], response[128];
          snprintf(command, sizeof(command), "AT+CGDCONT=1,\"IP\",\"%s\"\r\n",
                   request.apn_req.apn);
          sim4g_at_send_and_wait(command, response, sizeof(response), 5000);
          xSemaphoreGive(s_at_port_mutex);
        }
        break;
      }
      case REQ_TYPE_SMS: {
        bool res = send_sms_internal(request.sms_req.phone_number,
                                     request.sms_req.message);
        if (request.sms_req.callback)
          request.sms_req.callback(res);
        break;
      }
      }
    }
  }
}
