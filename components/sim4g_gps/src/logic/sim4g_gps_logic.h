#ifndef SIM4G_GPS_LOGIC_H
#define SIM4G_GPS_LOGIC_H

/**
 * @file sim4g_gps_logic.h
 * @brief Logic API for controlling GPS functionality via SIM4G AT commands.
 */

#include "device_state_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Callback function type to return asynchronous GPS data.
 */
typedef void (*sim4g_gps_location_callback_t)(const gps_location_t *gps_data);

/**
 * @brief Initializes the GPS logic task (worker task).
 */
esp_err_t sim4g_gps_logic_init(void);

/**
 * @brief De-initializes the GPS logic and cleans up tasks/resources.
 * @note Đây là hàm bạn đang thiếu trong file .h
 */
esp_err_t sim4g_gps_logic_deinit(void);

/**
 * @brief Queues an asynchronous request to get the current GPS location.
 * @param callback The function to be called with the GPS data once obtained.
 */
esp_err_t sim4g_gps_logic_request_location(sim4g_gps_location_callback_t callback);

#ifdef __cplusplus
}
#endif

#endif // SIM4G_GPS_LOGIC_H
