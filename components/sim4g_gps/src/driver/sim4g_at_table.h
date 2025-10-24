#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------
// Enumeration of SIM4G AT Command IDs (Refactored)
// -----------------------------------------------------------
typedef enum {
  // Basic & Config
  SIM4G_AT_CMD_TEST_ID,
  SIM4G_AT_CMD_GET_FIRMWARE_ID,
  SIM4G_AT_CMD_ECHO_OFF_ID,
  SIM4G_AT_CMD_SAVE_CFG_ID,
  SIM4G_AT_CMD_GET_MODULE_INFO_ID,
  SIM4G_AT_CMD_GET_IMEI_ID,
  SIM4G_AT_CMD_CHECK_SIM_ID,
  SIM4G_AT_CMD_GET_IMSI_ID,
  SIM4G_AT_CMD_GET_ICCID_ID,

  // Network & Registration
  SIM4G_AT_CMD_SIGNAL_QUALITY_ID,
  SIM4G_AT_CMD_GET_OPERATOR_ID,
  SIM4G_AT_CMD_GET_NETWORK_TYPE_ID,
  SIM4G_AT_CMD_ATTACH_STATUS_ID,
  SIM4G_AT_CMD_REGISTRATION_STATUS_ID,

  // ⚠️ Bổ sung: Các lệnh cấu hình mạng thiết yếu
  SIM4G_AT_CMD_NETWORK_ATTACH_ID, /**< AT+CGATT=1 (GPRS/LTE attach) */
  SIM4G_AT_CMD_ERROR_FORMAT_ID,   /**< AT+CMEE=2 (Bật mã lỗi chi tiết) */

  // SMS
  SIM4G_AT_CMD_GET_SMS_MODE_ID,
  SIM4G_AT_CMD_GET_CHARSET_ID,
  SIM4G_AT_CMD_SMS_MODE_TEXT_ID,
  SIM4G_AT_CMD_SET_CHARSET_GSM_ID,
  SIM4G_AT_CMD_SEND_SMS_PREFIX_ID,  /**< AT+CMGS=" (Phần prefix) */
  SIM4G_AT_CMD_SMS_CTRL_Z_ID,       /**< \x1A (Kết thúc SMS) */
  SIM4G_AT_CMD_SMS_NOTIFICATION_ID, /**< AT+CNMI (Cấu hình thông báo SMS) */

  // Call
  SIM4G_AT_CMD_ANSWER_CALL_ID,
  SIM4G_AT_CMD_HANGUP_CALL_ID,

  // GPS & Location
  SIM4G_AT_CMD_GPS_ENABLE_ID,
  SIM4G_AT_CMD_GPS_DISABLE_ID,
  SIM4G_AT_CMD_GPS_STATUS_ID,
  SIM4G_AT_CMD_GPS_LOCATION_ID,
  SIM4G_AT_CMD_GPS_AUTOGPS_ON_ID,
  SIM4G_AT_CMD_GPS_OUTPORT_USB_ID,
  SIM4G_AT_CMD_GPS_XTRA_ENABLE_ID,
  SIM4G_AT_CMD_GPS_UTC_TIME_ID,
  SIM4G_AT_CMD_CELL_LOCATE_ID,

  // APN - Lệnh cần tham số, dùng ID này để lấy prefix
  SIM4G_AT_CMD_SET_APN_ID, /**< AT+CGDCONT=1,"IP"," (Phần prefix APN) */

  SIM4G_AT_CMD_MAX_COUNT
} sim4g_at_cmd_id_t;

// -----------------------------------------------------------
// Structure for a SIM4G AT command
// -----------------------------------------------------------
typedef struct {
  sim4g_at_cmd_id_t id;
  const char *cmd_string;
  uint32_t timeout_ms;
} sim4g_at_command_t;

// -----------------------------------------------------------
// Global AT Command Table (extern)
// -----------------------------------------------------------
extern const sim4g_at_command_t sim4g_at_command_table[SIM4G_AT_CMD_MAX_COUNT];

#ifdef __cplusplus
}
#endif
