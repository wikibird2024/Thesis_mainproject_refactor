#ifndef SIM4G_AT_TABLE_H
#define SIM4G_AT_TABLE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// -----------------------------------------------------------
// Enumeration of SIM4G AT Command IDs (Refactored)
// -----------------------------------------------------------
typedef enum {
  // Basic & Config
  SIM4G_AT_CMD_TEST,
  SIM4G_AT_CMD_GET_FIRMWARE,
  SIM4G_AT_CMD_ECHO_OFF,
  SIM4G_AT_CMD_SAVE_CFG,
  SIM4G_AT_CMD_GET_MODULE_INFO,
  SIM4G_AT_CMD_GET_IMEI,
  SIM4G_AT_CMD_CHECK_SIM,
  SIM4G_AT_CMD_GET_IMSI,
  SIM4G_AT_CMD_GET_ICCID,

  // Network & Registration
  SIM4G_AT_CMD_SIGNAL_QUALITY,
  SIM4G_AT_CMD_GET_OPERATOR,
  SIM4G_AT_CMD_GET_NETWORK_TYPE,
  SIM4G_AT_CMD_ATTACH_STATUS,
  SIM4G_AT_CMD_REGISTRATION_STATUS,

  /* Các lệnh cấu hình mạng thiết yếu */
  SIM4G_AT_CMD_NETWORK_ATTACH, /**< AT+CGATT=1 (GPRS/LTE attach) */
  SIM4G_AT_CMD_ERROR_FORMAT,   /**< AT+CMEE=2 (Bật mã lỗi chi tiết) */

  // SMS
  SIM4G_AT_CMD_GET_SMS_MODE,
  SIM4G_AT_CMD_GET_CHARSET,
  SIM4G_AT_CMD_SMS_MODE_TEXT,
  SIM4G_AT_CMD_SET_CHARSET_GSM,
  SIM4G_AT_CMD_SEND_SMS_PREFIX,  /**< AT+CMGS=" (Phần prefix) */
  SIM4G_AT_CMD_SMS_CTRL_Z,       /**< \x1A (Kết thúc SMS) */
  SIM4G_AT_CMD_SMS_NOTIFICATION, /**< AT+CNMI (Cấu hình thông báo SMS) */

  // Call
  SIM4G_AT_CMD_ANSWER_CALL,
  SIM4G_AT_CMD_HANGUP_CALL,

  // GPS & Location
  SIM4G_AT_CMD_GPS_ENABLE,
  SIM4G_AT_CMD_GPS_DISABLE,
  SIM4G_AT_CMD_GPS_STATUS,
  SIM4G_AT_CMD_GPS_LOCATION,
  SIM4G_AT_CMD_GPS_AUTOGPS_ON,
  SIM4G_AT_CMD_GPS_OUTPORT_USB,
  SIM4G_AT_CMD_GPS_XTRA_ENABLE,
  SIM4G_AT_CMD_GPS_UTC_TIME,
  SIM4G_AT_CMD_CELL_LOCATE,

  // APN - Lệnh cần tham số, dùng ID này để lấy prefix
  SIM4G_AT_CMD_SET_APN, /**< AT+CGDCONT=1,"IP"," (Phần prefix APN) */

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

#endif // SIM4G_AT_TABLE_H
