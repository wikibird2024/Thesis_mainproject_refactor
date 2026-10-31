#ifndef ALERT_COORDINATOR_H
#define ALERT_COORDINATOR_H

#include "device_state.h"       // Cần cho DEVICE_STATE_PHONE_MAX_LEN
#include "device_state_types.h" // Cần cho gps_location_t
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Kết quả gửi alert chi tiết từng kênh
 */
typedef enum {
  ALERT_RESULT_NONE = 0x00,        /**< Không kênh nào thành công */
  ALERT_RESULT_SMS_FAIL = 1 << 0,  /**< SMS gửi thất bại */
  ALERT_RESULT_MQTT_FAIL = 1 << 1, /**< MQTT gửi thất bại */
  ALERT_RESULT_GPS_FAIL =
      1 << 2, /**< Không có GPS fix hoặc dữ liệu không hợp lệ */
  ALERT_RESULT_SUCCESS = 1 << 3, /**< Ít nhất một kênh thành công */
} alert_result_t;

/**
 * @brief Kích hoạt chuỗi cảnh báo đầy đủ (Buzzer, LED, SMS, MQTT) sau khi phát
 * hiện ngã
 *
 * @param gps_data Con trỏ đến dữ liệu GPS cần thiết để gửi vị trí (có thể NULL)
 * @return ESP_OK nếu ít nhất một kênh alert thành công, ESP_FAIL nếu tất cả
 * thất bại
 *
 * @note Hàm này có thể blocking nếu được gọi trực tiếp. Nên gọi từ worker task
 * nếu muốn non-blocking.
 */
esp_err_t alert_coordinator_trigger_fall_alert(const gps_location_t *gps_data);

#ifdef __cplusplus
}
#endif

#endif // ALERT_COORDINATOR_H
