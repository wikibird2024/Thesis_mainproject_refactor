/**
 * @file sim4g_at.c
 * @brief Thread-safe AT command driver using a Mutex.
 */

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"

#include "comm_uart.h"
#include "sim4g_at.h"
#include "sim4g_at_table.h"

// -----------------------------------------------------------------------------
// Global Variables & Configuration
// -----------------------------------------------------------------------------
static const char *TAG = "SIM4G_AT_DRIVER";

#define SIM4G_UART_PORT_NUM  CONFIG_SIM4G_GPS_UART_PORT
#define SIM4G_UART_TX_PIN    CONFIG_SIM4G_GPS_UART_TX_PIN
#define SIM4G_UART_RX_PIN    CONFIG_SIM4G_GPS_UART_RX_PIN
#define SIM4G_UART_BAUD_RATE CONFIG_SIM4G_GPS_BAUD_RATE

/* Mutex quản lý truy cập UART an toàn giữa các Task */
SemaphoreHandle_t s_at_port_mutex = NULL;

// -----------------------------------------------------------------------------
// Khởi tạo và Giải phóng Driver
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_init(void)
{
    if (s_at_port_mutex != NULL) {
        return ESP_OK; // Tranh khoi tai nhieu lan
    }

    // 1. Khởi tạo UART
    esp_err_t err = comm_uart_init(SIM4G_UART_PORT_NUM, SIM4G_UART_TX_PIN, SIM4G_UART_RX_PIN, SIM4G_UART_BAUD_RATE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "comm_uart_init failed: %s", esp_err_to_name(err));
        return err;
    }

    // 2. Tạo Mutex
    s_at_port_mutex = xSemaphoreCreateMutex();
    if (s_at_port_mutex == NULL) {
        ESP_LOGE(TAG, "Failed to create Mutex");
        comm_uart_deinit(SIM4G_UART_PORT_NUM);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "SIM4G AT driver initialized.");
    return ESP_OK;
}

esp_err_t sim4g_at_deinit(void)
{
    esp_err_t err_uart = comm_uart_deinit(SIM4G_UART_PORT_NUM);

    if (s_at_port_mutex != NULL) {
        vSemaphoreDelete(s_at_port_mutex);
        s_at_port_mutex = NULL;
    }

    return err_uart;
}

// -----------------------------------------------------------------------------
// Send and wait (Internal logic)
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_send_and_wait(const char *command, char *response_buffer, size_t buffer_size, uint32_t timeout_ms)
{

    if (s_at_port_mutex == NULL)
        return ESP_ERR_INVALID_STATE;

    const TickType_t mutex_timeout_ticks = pdMS_TO_TICKS(timeout_ms + 500);

    // 1. LẤY MUTEX
    if (xSemaphoreTake(s_at_port_mutex, mutex_timeout_ticks) != pdTRUE) {
        ESP_LOGE(TAG, "Mutex timeout for cmd: %s", command);
        return ESP_ERR_TIMEOUT;
    }

    // 2. Gửi qua UART
    comm_result_t result = comm_uart_send_command(
        SIM4G_UART_PORT_NUM, command, response_buffer, buffer_size, timeout_ms);

    // 3. GIẢI PHÓNG MUTEX
    xSemaphoreGive(s_at_port_mutex);

    // 4. Mapping kết quả
    switch (result) {
        case COMM_SUCCESS:
            return ESP_OK;
        case COMM_TIMEOUT:
            return ESP_ERR_TIMEOUT;
        case COMM_INVALID_PARAM:
            return ESP_ERR_INVALID_ARG;
        default:
            return ESP_FAIL;
    }
}

// -----------------------------------------------------------------------------
// Gửi theo ID (Public API)
// -----------------------------------------------------------------------------

esp_err_t sim4g_at_send_by_id(sim4g_at_cmd_id_t cmd_id, char *response_buffer, size_t buffer_size, uint32_t timeout_ms)
{

    if (cmd_id >= SIM4G_AT_CMD_MAX_COUNT)
        return ESP_ERR_INVALID_ARG;

    const char *command = sim4g_at_command_table[cmd_id].cmd_string;
    if (command == NULL || *command == '\0')
        return ESP_ERR_INVALID_ARG;

    uint32_t actual_timeout =
        (timeout_ms > 0) ? timeout_ms : sim4g_at_command_table[cmd_id].timeout_ms;

    return sim4g_at_send_and_wait(command, response_buffer, buffer_size, actual_timeout);
}
