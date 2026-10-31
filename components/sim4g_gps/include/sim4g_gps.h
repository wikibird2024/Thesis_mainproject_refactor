#ifndef SIM4G_GPS_H
#define SIM4G_GPS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "device_state_types.h"
#include "esp_err.h"

// -----------------------------------------------------------------------------
// Callback function prototypes
// -----------------------------------------------------------------------------
/**
 * @brief Callback function to return GPS data.
 * @param gps_data A pointer to the received GPS data.
 */
typedef void (*sim4g_gps_location_callback_t)(const gps_location_t *gps_data);

/**
 * @brief Callback function to signal SMS sending result.
 * @param success True if the SMS was sent successfully, false otherwise.
 */
typedef void (*sim4g_gps_sms_callback_t)(bool success);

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
esp_err_t sim4g_gps_request_location(sim4g_gps_location_callback_t callback);

/**
 * @brief Sends an SMS message to a specified phone number asynchronously.
 * The number is provided by the calling component (e.g., app_main or
 * device_state).
 * @param phone_number The recipient's phone number as a null-terminated string.
 * @param message The message content.
 * @param callback The function to be called with the result.
 * @return ESP_OK if the request is successfully queued.
 */
esp_err_t sim4g_gps_send_sms(const char *phone_number, const char *message,
                             sim4g_gps_sms_callback_t callback);

// HÀM sim4g_gps_set_phone_number()

#ifdef __cplusplus
}
#endif

#endif // SIM4G_GPS_H
