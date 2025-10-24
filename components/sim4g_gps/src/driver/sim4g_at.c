/**
 * @file sim4g_at.c
 * @brief Thread-safe AT command driver using a Mutex.
 */

// 1. FREE RTOS & ESP-IDF (Kiểu dữ liệu cơ bản phải được include trước)
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

// 2. Component Headers và Dependency
#include "comm_uart.h" // Chứa định nghĩa comm_result_t và comm_uart_send_command
#include "sim4g_at.h"
#include "sim4g_at_table.h"

// -----------------------------------------------------------------------------
// Global Variables & Configuration
// -----------------------------------------------------------------------------

static const char *TAG = "SIM4G_AT_DRIVER";

// Các macro Kconfig (Giả định được định nghĩa trong sdkconfig)
#define SIM4G_UART_PORT_NUM CONFIG_SIM4G_GPS_UART_PORT
#define SIM4G_UART_TX_PIN CONFIG_SIM4G_GPS_UART_TX_PIN
#define SIM4G_UART_RX_PIN CONFIG_SIM4G_GPS_UART_RX_PIN
#define SIM4G_UART_BAUD_RATE CONFIG_SIM4G_GPS_BAUD_RATE

// ĐỊNH NGHĨA MUTEX (Đã được khai báo extern trong sim4g_at.h)
SemaphoreHandle_t s_at_port_mutex = NULL;

// -----------------------------------------------------------------------------
// Khởi tạo và Giải phóng Driver
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_init(void) {
  esp_err_t err = ESP_OK;

  // 1. Khởi tạo UART
  err = comm_uart_init(SIM4G_UART_PORT_NUM, SIM4G_UART_TX_PIN,
                       SIM4G_UART_RX_PIN, SIM4G_UART_BAUD_RATE);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "comm_uart_init failed with error: %s", esp_err_to_name(err));
    return err;
  }

  // 2. Tạo Mutex
  s_at_port_mutex = xSemaphoreCreateMutex();
  if (s_at_port_mutex == NULL) {
    ESP_LOGE(TAG, "FATAL: Failed to create AT mutex. De-initializing UART.");
    comm_uart_deinit(SIM4G_UART_PORT_NUM); // Xử lý lỗi rò rỉ tài nguyên
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "SIM4G AT driver initialized. Mutex created.");
  return ESP_OK;
}

esp_err_t sim4g_at_deinit(void) {
  esp_err_t err_uart = comm_uart_deinit(SIM4G_UART_PORT_NUM);

  if (s_at_port_mutex != NULL) {
    vSemaphoreDelete(s_at_port_mutex);
    s_at_port_mutex = NULL;
  }

  if (err_uart != ESP_OK) {
    ESP_LOGE(TAG, "UART deinit failed: %s", esp_err_to_name(err_uart));
    return err_uart;
  }

  ESP_LOGI(TAG, "SIM4G AT driver deinitialized.");
  return ESP_OK;
}

// -----------------------------------------------------------------------------
// Gửi và chờ (Send and Wait)
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_send_and_wait(const char *command, char *response_buffer,
                                 size_t buffer_size, uint32_t timeout_ms) {

  // Khoảng thời gian chờ Mutex (timeout_ms + 500ms an toàn)
  const TickType_t mutex_timeout_ticks = pdMS_TO_TICKS(timeout_ms + 500);

  // 1. LẤY MUTEX
  if (xSemaphoreTake(s_at_port_mutex, mutex_timeout_ticks) != pdTRUE) {
    ESP_LOGE(TAG,
             "FATAL: Failed to get AT Mutex for cmd '%.30s'. Timeout: %dms.",
             command, (int)pdTICKS_TO_MS(mutex_timeout_ticks));
    return ESP_ERR_TIMEOUT;
  }

  // 2. Gửi lệnh AT qua UART
  comm_result_t result = comm_uart_send_command(
      SIM4G_UART_PORT_NUM, command, response_buffer, buffer_size, timeout_ms);

  // 3. GIẢI PHÓNG MUTEX
  xSemaphoreGive(s_at_port_mutex);

  // 4. Mapping lỗi
  switch (result) {
  case COMM_SUCCESS:
    ESP_LOGD(TAG, "Command '%.30s' sent successfully.", command);
    return ESP_OK;
  case COMM_TIMEOUT:
    ESP_LOGE(TAG, "Command '%.30s' timeout (%dms).", command, timeout_ms);
    return ESP_ERR_TIMEOUT;
  // 💥 ĐÃ SỬA LỖI: Thay COMM_INVALID_ARG bằng COMM_INVALID_PARAM
  case COMM_INVALID_PARAM:
    return ESP_ERR_INVALID_ARG;
  default:
    ESP_LOGE(TAG, "Command '%.30s' failed with comm_result_t: %d", command,
             result);
    return ESP_FAIL;
  }
}

// -----------------------------------------------------------------------------
// Gửi theo ID (Send by ID)
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_send_by_id(sim4g_at_cmd_id_t cmd_id, char *response_buffer,
                              size_t buffer_size, uint32_t timeout_ms) {

  if (cmd_id >= SIM4G_AT_CMD_MAX_COUNT) {
    ESP_LOGE(TAG, "Invalid AT command ID: %d", cmd_id);
    return ESP_ERR_INVALID_ARG;
  }

  const char *command = sim4g_at_command_table[cmd_id].cmd_string;

  if (command == NULL || *command == '\0') {
    ESP_LOGE(TAG, "AT command string is NULL or empty for ID: %d", cmd_id);
    return ESP_ERR_INVALID_ARG;
  }

  // Ưu tiên timeout truyền vào, nếu không thì dùng từ bảng
  uint32_t actual_timeout;
  if (timeout_ms > 0) {
    actual_timeout = timeout_ms;
  } else {
    actual_timeout = sim4g_at_command_table[cmd_id].timeout_ms;
  }

  return sim4g_at_send_and_wait(command, response_buffer, buffer_size,
                                actual_timeout);
}
