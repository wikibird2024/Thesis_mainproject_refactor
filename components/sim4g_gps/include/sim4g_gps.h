#ifndef SIM4G_GPS_H
#define SIM4G_GPS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "data_manager_types.h"
#include "esp_err.h"

// -----------------------------------------------------------------------------
// Callback function prototypes
// -----------------------------------------------------------------------------
/**
 * @brief Callback function to return GPS data.
 * @param gps_data A pointer to the received GPS data.
 */
typedef void (*sim4g_gps_data_callback_t)(const gps_data_t *gps_data);

/**
 * @brief Callback function to signal SMS sending result.
 * @param success True if the SMS was sent successfully, false otherwise.
 */
typedef void (*sim4g_network_sms_callback_t)(bool success);

// -----------------------------------------------------------------------------
// Public API
// -----------------------------------------------------------------------------
/**
 * @brief Initializes the SIM4G GPS component and all its sub-layers.
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t sim4g_gps_init(void);

/**
 * @brief Requests the current GPS location asynchronously.
 * The result will be returned via the provided callback.
 * @param callback The function to be called with the GPS data.
 * @return ESP_OK if the request is successfully queued.
 */
esp_err_t sim4g_gps_request_location(sim4g_gps_data_callback_t callback);

/**
 * @brief Sends an SMS message to a specified phone number asynchronously.
 * The number is provided by the calling component (e.g., app_main or
 * data_manager).
 * @param phone_number The recipient's phone number as a null-terminated string.
 * @param message The message content.
 * @param callback The function to be called with the result.
 * @return ESP_OK if the request is successfully queued.
 */
esp_err_t sim4g_gps_send_sms(const char *phone_number, const char *message,
                             sim4g_network_sms_callback_t callback);

// HÀM sim4g_gps_set_phone_number() ĐÃ BỊ XÓA

#ifdef __cplusplus
}
#endif

#endif // SIM4G_GPS_H
