/**
 * @file sim4g_network_logic.c
 * @brief Logic xử lý mạng SIM/4G bằng Worker Task và Queue (Refactor an toàn).
 */
#include "sim4g_network_logic.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h" // Cần cho việc sử dụng s_at_port_mutex (kiến trúc cũ)
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_at_table.h"
#include <stdbool.h>
#include <stdio.h> // Cần cho snprintf
#include <string.h>

static const char *TAG = "SIM4G_NETWORK_LOGIC";

// ────────────────────────────────────────────────────────────────────────
// Khai báo Toàn cục (Global Declarations)
// ────────────────────────────────────────────────────────────────────────
// ⚠️ LƯU Ý KIẾN TRÚC: Việc tham chiếu trực tiếp Mutex này là yếu.
// Nếu Mutex đã được khai báo extern trong sim4g_at.h, nó sẽ biên dịch.
extern SemaphoreHandle_t s_at_port_mutex;

#define NETWORK_REQUEST_QUEUE_SIZE 10
#define NETWORK_TASK_STACK_SIZE 6144

// -----------------------------------------------------------------------------
// Request types and struct
// -----------------------------------------------------------------------------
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

// -----------------------------------------------------------------------------
// Queue and task
// -----------------------------------------------------------------------------
static QueueHandle_t s_network_request_queue = NULL;
static void network_logic_task(void *pvParameters);
static bool send_sms_internal(const char *phone_number, const char *message);
// Loại bỏ timeout_ms khỏi tham số vì nó nên được lấy từ table

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------
esp_err_t sim4g_network_logic_init(void) {
  ESP_LOGD(TAG, "Starting network logic initialization.");

  s_network_request_queue =
      xQueueCreate(NETWORK_REQUEST_QUEUE_SIZE, sizeof(network_request_t));
  if (!s_network_request_queue) {
    ESP_LOGE(TAG, "Failed to create network request queue.");
    return ESP_FAIL;
  }

  BaseType_t result = xTaskCreate(network_logic_task, "network_logic_task",
                                  NETWORK_TASK_STACK_SIZE, NULL, 5, NULL);
  if (result != pdPASS) {
    ESP_LOGE(TAG, "Failed to create network logic task. Stack: %d bytes.",
             NETWORK_TASK_STACK_SIZE);
    vQueueDelete(s_network_request_queue);
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "Network logic initialized (Stack: %d bytes, Queue Size: %d).",
           NETWORK_TASK_STACK_SIZE, NETWORK_REQUEST_QUEUE_SIZE);
  return ESP_OK;
}

esp_err_t sim4g_network_logic_configure_apn(const char *apn) {
  network_request_t request = {.type = REQ_TYPE_APN};

  // An toàn copy
  strncpy(request.apn_req.apn, apn, sizeof(request.apn_req.apn) - 1);
  request.apn_req.apn[sizeof(request.apn_req.apn) - 1] = '\0';

  ESP_LOGI(TAG, "-> [REQUEST] Queuing APN configuration request for: %s", apn);

  if (xQueueSend(s_network_request_queue, &request, pdMS_TO_TICKS(100)) !=
      pdPASS) {
    ESP_LOGE(TAG, "APN request queue full. Failed to queue APN: %s", apn);
    return ESP_FAIL;
  }
  ESP_LOGD(TAG, "APN request successfully queued.");
  return ESP_OK;
}

esp_err_t sim4g_network_logic_send_sms(const char *phone_number,
                                       const char *message,
                                       sim4g_network_sms_callback_t callback) {
  network_request_t request = {.type = REQ_TYPE_SMS};

  // An toàn copy
  strncpy(request.sms_req.phone_number, phone_number,
          sizeof(request.sms_req.phone_number) - 1);
  request.sms_req.phone_number[sizeof(request.sms_req.phone_number) - 1] = '\0';
  strncpy(request.sms_req.message, message,
          sizeof(request.sms_req.message) - 1);
  request.sms_req.message[sizeof(request.sms_req.message) - 1] = '\0';
  request.sms_req.callback = callback;

  ESP_LOGI(TAG, "-> [REQUEST] Queuing SMS request to %s.", phone_number);

  if (xQueueSend(s_network_request_queue, &request, pdMS_TO_TICKS(100)) !=
      pdPASS) {
    ESP_LOGE(TAG, "SMS request queue full. Failed to queue SMS to %s.",
             phone_number);
    return ESP_FAIL;
  }
  ESP_LOGD(TAG, "SMS request successfully queued.");
  return ESP_OK;
}

// -----------------------------------------------------------------------------
// Internal SMS sending function (SỬA LỖI PROTOCOL)
// -----------------------------------------------------------------------------
static bool send_sms_internal(const char *phone_number, const char *message) {

  // Thời gian chờ Mutex an toàn
  const TickType_t mutex_timeout_ticks = pdMS_TO_TICKS(5000);

  // ⚠️ ĐIỂM SỐNG CÒN 1: Bắt buộc phải khóa Mutex chung trước khi dùng kênh AT
  if (xSemaphoreTake(s_at_port_mutex, mutex_timeout_ticks) != pdTRUE) {
    ESP_LOGE(TAG, "FATAL: Failed to acquire AT Mutex (Timeout).");
    return false;
  }

  bool success = false;
  char response[256]; // Giảm kích thước response buffer

  do { // Dùng do-while(0) cho logic thoát nhanh

    // 1. Set SMS text mode (Cần thiết trước khi gửi)
    if (sim4g_at_send_by_id(SIM4G_AT_CMD_SMS_MODE_TEXT_ID, response,
                            sizeof(response), 0) != ESP_OK) {
      ESP_LOGE(TAG, "<- [SMS_AT] FAILED to set SMS text mode.");
      break;
    }

    // 2. Gửi lệnh AT+CMGS="<phone_number>"\r\n và chờ PROMPT (>)
    // ⚠️ FIX 3: Xây dựng lệnh CMGS hoàn chỉnh, không dùng prefix thiếu
    char command[128];
    snprintf(command, sizeof(command), "AT+CMGS=\"%s\"\r\n", phone_number);

    // Timeout cho CMGS là 5s (lấy từ table)
    uint32_t cmgs_timeout =
        sim4g_at_command_table[SIM4G_AT_CMD_SEND_SMS_PREFIX_ID].timeout_ms;

    if (sim4g_at_send_and_wait(command, response, sizeof(response),
                               cmgs_timeout) != ESP_OK) {
      ESP_LOGE(TAG, "<- [SMS_AT] FAILED to send CMGS command or get prompt.");
      break;
    }
    // Kiểm tra Prompt (>) - Cần kiểm tra response từ comm_uart_send_command
    // Nếu comm_uart_send_command không trả về response ngay sau ">", logic này
    // cần điều chỉnh Giả định comm_uart trả về phần cuối cùng (có thể là OK
    // hoặc >)
    if (strstr(response, ">") == NULL) {
      ESP_LOGE(
          TAG,
          "<- [SMS_AT] FAILED to get SMS prompt (No '>'). Response: '%.50s'",
          response);
      break;
    }

    // 3. Gửi nội dung tin nhắn + Ký tự kết thúc (Ctrl+Z)
    // ⚠️ FIX 4: Gửi nội dung + Ctrl+Z. Cần timeout dài (5-10s) cho quá trình gửi
    char full_message[200];
    snprintf(full_message, sizeof(full_message), "%s\x1A",
             message); // Gửi tin nhắn và kết thúc bằng Ctrl+Z

    // Timeout cho Ctrl+Z là 5000ms (từ table SIM4G_AT_CMD_SMS_CTRL_Z_ID)
    uint32_t ctrlz_timeout =
        sim4g_at_command_table[SIM4G_AT_CMD_SMS_CTRL_Z_ID].timeout_ms;

    if (sim4g_at_send_and_wait(full_message, response, sizeof(response),
                               ctrlz_timeout) != ESP_OK) {
      ESP_LOGE(TAG,
               "<- [SMS_AT] FAILED to send message or receive confirmation.");
      break;
    }

    // Kiểm tra confirmation +CMGS:
    if (strstr(response, "+CMGS:") == NULL) {
      ESP_LOGE(TAG,
               "<- [SMS_AT] FAILED to confirm SMS send (No +CMGS:). Response: "
               "'%.50s'",
               response);
      break;
    }

    // Thành công
    ESP_LOGI(TAG, "<- [SMS_AT] SMS sent successfully.");
    success = true;

  } while (0);

  // ⚠️ ĐIỂM SỐNG CÒN 2: Bắt buộc phải giải phóng Mutex
  xSemaphoreGive(s_at_port_mutex);
  return success;
}

// -----------------------------------------------------------------------------
// Task to process queued requests
// -----------------------------------------------------------------------------
static void network_logic_task(void *pvParameters) {
  network_request_t request;

  while (1) {
    if (xQueueReceive(s_network_request_queue, &request, portMAX_DELAY) ==
        pdTRUE) {

      ESP_LOGI(TAG, "<- [PROCESS] Received request type: %s",
               request.type == REQ_TYPE_APN ? "APN" : "SMS");

      switch (request.type) {
      case REQ_TYPE_APN: {
        // APN cần Mutex (do không dùng hàm con)
        if (xSemaphoreTake(s_at_port_mutex, pdMS_TO_TICKS(5000)) != pdTRUE) {
          ESP_LOGE(TAG, "FATAL: Failed to acquire AT Mutex for APN.");
          break;
        }

        // ⚠️ FIX 1: Xây dựng lệnh APN hoàn chỉnh (Không dùng prefix thiếu từ
        // table)
        char command[128];
        char response[128];

        // AT+CGDCONT=1,"IP","<APN>"\r\n
        snprintf(command, sizeof(command), "AT+CGDCONT=1,\"IP\",\"%s\"\r\n",
                 request.apn_req.apn);

        uint32_t apn_timeout =
            sim4g_at_command_table[SIM4G_AT_CMD_SET_APN_ID].timeout_ms;

        if (sim4g_at_send_and_wait(command, response, sizeof(response),
                                   apn_timeout) == ESP_OK &&
            strstr(response, "OK") != NULL) {
          ESP_LOGI(TAG, "APN configured successfully: %s", request.apn_req.apn);
        } else {
          ESP_LOGE(TAG, "Failed to configure APN. Response: '%.50s'", response);
        }

        xSemaphoreGive(s_at_port_mutex); // Giải phóng Mutex
        break;
      }

      case REQ_TYPE_SMS: {
        // Mutex đã được xử lý trong send_sms_internal()
        bool sms_success = send_sms_internal(request.sms_req.phone_number,
                                             request.sms_req.message);

        if (request.sms_req.callback) {
          request.sms_req.callback(sms_success);
        }
        break;
      }

      default:
        ESP_LOGW(TAG, "Unknown network request type.");
        break;
      }
    }
  }
}
