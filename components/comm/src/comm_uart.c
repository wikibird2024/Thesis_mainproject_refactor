#include "comm_uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h" // For ESP_IDF_COMPONENTS_COMM_UART_QUEUE_SIZE
#include <stdlib.h>
#include <string.h>

static const char *TAG = "COMM_UART";

// Local state variables for UART driver.
// Note: This version still assumes a single UART. We'll address multi-UART
// support later.
static bool s_is_uart_initialized = false;
static uart_port_t s_uart_port = UART_NUM_MAX;
static QueueHandle_t s_uart_queue;
static TaskHandle_t s_uart_event_task_handle;
static SemaphoreHandle_t s_uart_mutex;
static char s_uart_response_buffer[512]; // Fixed buffer size for this version
static TaskHandle_t s_waiting_task_handle = NULL;

static void uart_event_task(void *pvParameters) {
  uart_event_t event;
  uint8_t *rx_bytes = (uint8_t *)malloc(512);
  if (!rx_bytes) {
    ESP_LOGE(TAG, "Failed to allocate memory");
    vTaskDelete(NULL);
  }

  while (1) {
    if (xQueueReceive(s_uart_queue, (void *)&event, portMAX_DELAY)) {
      if (xSemaphoreTake(s_uart_mutex, portMAX_DELAY) == pdTRUE) {
        switch (event.type) {
        case UART_DATA:
          int len = uart_read_bytes(s_uart_port, rx_bytes, event.size, 0);
          if (len > 0) {
            if (s_waiting_task_handle != NULL) {
              if (strlen(s_uart_response_buffer) + len <
                  sizeof(s_uart_response_buffer)) {
                strncat(s_uart_response_buffer, (char *)rx_bytes, len);
                if (strchr(s_uart_response_buffer, '\n') != NULL) {
                  xTaskNotifyGive(s_waiting_task_handle);
                  s_waiting_task_handle = NULL;
                }
              }
            } else {
              ESP_LOGW(TAG, "UART rx_bytes received but no task is waiting.");
            }
          }
          break;
        case UART_FIFO_OVF:
          uart_flush_input(s_uart_port);
          xQueueReset(s_uart_queue);
          break;
        case UART_BUFFER_FULL:
          uart_flush_input(s_uart_port);
          xQueueReset(s_uart_queue);
          break;
        default:
          break;
        }
        xSemaphoreGive(s_uart_mutex);
      }
    }
  }
  free(rx_bytes);
  vTaskDelete(NULL);
}

esp_err_t comm_uart_init(int uart_num, int tx_pin, int rx_pin, int baud_rate) {
  if (s_is_uart_initialized && s_uart_port == uart_num) {
    return ESP_OK; // Already initialized for this port
  }
  if (s_is_uart_initialized && s_uart_port != uart_num) {
    ESP_LOGE(
        TAG,
        "UART already initialized on a different port. Call deinit first.");
    return ESP_FAIL; // Indicate that another instance is active
  }

  const uart_config_t uart_config = {
      .baud_rate = baud_rate,
      .data_bits = UART_DATA_8_BITS,
      .parity = UART_PARITY_DISABLE,
      .stop_bits = UART_STOP_BITS_1,
      .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
      .source_clk = UART_SCLK_DEFAULT,
  };

  esp_err_t ret =
      uart_driver_install(uart_num, sizeof(s_uart_response_buffer) * 2,
                          sizeof(s_uart_response_buffer) * 2, 20, &s_uart_queue,
                          0); // Using fixed queue size for now
  if (ret != ESP_OK)
    return ret;

  ret = uart_param_config(uart_num, &uart_config);
  if (ret != ESP_OK) {
    uart_driver_delete(uart_num);
    return ret;
  }

  ret = uart_set_pin(uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE,
                     UART_PIN_NO_CHANGE);
  if (ret != ESP_OK) {
    uart_driver_delete(uart_num);
    return ret;
  }

  s_uart_mutex = xSemaphoreCreateMutex();
  if (s_uart_mutex == NULL)
    return ESP_FAIL;

  if (xTaskCreate(uart_event_task, "uart_event", 4096, NULL, 12,
                  &s_uart_event_task_handle) != pdPASS) {
    vSemaphoreDelete(s_uart_mutex);
    return ESP_FAIL;
  }

  s_uart_port = uart_num;
  s_is_uart_initialized = true;
  ESP_LOGI(TAG, "UART initialized on port %d", uart_num);
  return ESP_OK;
}

esp_err_t comm_uart_deinit(int uart_num) {
  if (!s_is_uart_initialized || s_uart_port != uart_num) {
    return ESP_OK;
  }

  if (s_uart_event_task_handle != NULL) {
    vTaskDelete(s_uart_event_task_handle);
  }
  if (s_uart_mutex != NULL) {
    vSemaphoreDelete(s_uart_mutex);
  }
  esp_err_t ret = uart_driver_delete(uart_num);
  if (ret == ESP_OK) {
    s_is_uart_initialized = false;
    s_uart_port = UART_NUM_MAX;
  }
  ESP_LOGI(TAG, "UART deinitialized on port %d", uart_num);
  return ret;
}

comm_result_t comm_uart_send_command(int uart_num, const char *command,
                                     char *response_buf, size_t buf_size,
                                     int timeout_ms) {
  if (!s_is_uart_initialized || s_uart_port != uart_num) {
    return COMM_NOT_INITIALIZED;
  }
  if (command == NULL || response_buf == NULL || buf_size == 0) {
    return COMM_INVALID_PARAM;
  }

  if (xSemaphoreTake(s_uart_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    if (s_waiting_task_handle != NULL) {
      xSemaphoreGive(s_uart_mutex);
      return COMM_RESOURCE_BUSY;
    }
    memset(s_uart_response_buffer, 0, sizeof(s_uart_response_buffer));
    s_waiting_task_handle = xTaskGetCurrentTaskHandle();
    xSemaphoreGive(s_uart_mutex);
  } else {
    return COMM_TIMEOUT;
  }

  int sent = uart_write_bytes(uart_num, command, strlen(command));
  if (sent < 0) {
    if (xSemaphoreTake(s_uart_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      s_waiting_task_handle = NULL;
      xSemaphoreGive(s_uart_mutex);
    }
    return COMM_FAILURE;
  }

  uint32_t notified_value = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(timeout_ms));
  if (xSemaphoreTake(s_uart_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    s_waiting_task_handle = NULL;
    if (notified_value == 1) {
      strncpy(response_buf, s_uart_response_buffer, buf_size - 1);
      response_buf[buf_size - 1] = '\0';
      xSemaphoreGive(s_uart_mutex);
      return COMM_SUCCESS;
    }
    xSemaphoreGive(s_uart_mutex);
  }

  return COMM_TIMEOUT;
}
