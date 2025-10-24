/**
 * @file sim4g_at.h
 * @brief Thread-safe AT command driver interface.
 */
#ifndef SIM4G_AT_H
#define SIM4G_AT_H

#include "esp_err.h"
#include "freertos/semphr.h"
#include "sim4g_at_table.h" // Cần cho sim4g_at_cmd_id_t
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ⚠️ FIX 2: Thêm khai báo extern cho Mutex
extern SemaphoreHandle_t s_at_port_mutex;

/**
 * @brief Khởi tạo AT driver (UART và Mutex).
 * @return ESP_OK nếu thành công.
 */
esp_err_t sim4g_at_init(void);

/**
 * @brief Giải phóng AT driver (Mutex và UART).
 * @return ESP_OK nếu thành công.
 */
esp_err_t sim4g_at_deinit(void); // ⚠️ FIX 1: Thêm hàm deinit

/**
 * @brief Gửi lệnh AT và chờ phản hồi.
 *
 * @param command Chuỗi lệnh AT (ví dụ: "AT+CIMI\r\n").
 * @param response_buffer Buffer để lưu trữ phản hồi.
 * @param buffer_size Kích thước tối đa của response_buffer.
 * @param timeout_ms Thời gian chờ tối đa cho lệnh (miligiây).
 * @return ESP_OK nếu lệnh thành công, ESP_ERR_TIMEOUT nếu hết thời gian chờ,
 * hoặc ESP_FAIL nếu lỗi khác.
 */
esp_err_t sim4g_at_send_and_wait(const char *command, char *response_buffer,
                                 size_t buffer_size, uint32_t timeout_ms);

/**
 * @brief Gửi lệnh AT theo ID định sẵn trong bảng lệnh.
 *
 * @param cmd_id ID của lệnh AT (từ sim4g_at_table.h).
 * @param response_buffer Buffer để lưu trữ phản hồi.
 * @param buffer_size Kích thước tối đa của response_buffer.
 * @param timeout_ms Thời gian chờ tùy chỉnh (0 để dùng timeout mặc định từ
 * bảng).
 * @return ESP_OK nếu thành công.
 */
esp_err_t sim4g_at_send_by_id(sim4g_at_cmd_id_t cmd_id, char *response_buffer,
                              size_t buffer_size, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif // SIM4G_AT_H
