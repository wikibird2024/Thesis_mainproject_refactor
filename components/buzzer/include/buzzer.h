#ifndef BUZZER_H
#define BUZZER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"
#include <stdint.h>

/**
 * @brief Initialize the buzzer (PWM setup via comm).
 */
esp_err_t buzzer_init(void);

// Hàm cốt lõi: Giữ lại để cho phép người dùng tùy chỉnh thời gian.
/**
 * @brief Beep the buzzer for the given duration (in ms).
 *
 * @param duration_ms Duration to beep.
 * @return esp_err_t ESP_OK if successful.
 */
esp_err_t buzzer_beep(uint32_t duration_ms);

// HÀM MỚI: Thêm hàm tiện lợi để sử dụng giá trị Kconfig.
/**
 * @brief Activates the buzzer for the duration defined in Kconfig
 * (CONFIG_BUZZER_ALERT_DURATION_MS).
 * * Đây là API khuyến nghị để sử dụng giá trị cảnh báo mặc định của hệ thống.
 * @return esp_err_t ESP_OK if successful.
 */
esp_err_t buzzer_activate(void);

/**
 * @brief Stop the buzzer immediately.
 */
esp_err_t buzzer_stop(void);

/**
 * @brief De-initialize the buzzer.
 */
esp_err_t buzzer_deinit(void);

#ifdef __cplusplus
}
#endif

#endif // BUZZER_H
