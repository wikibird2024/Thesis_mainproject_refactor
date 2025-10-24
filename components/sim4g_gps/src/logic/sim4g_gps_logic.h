#ifndef SIM4G_GPS_LOGIC_H
#define SIM4G_GPS_LOGIC_H

/**
 * @file sim4g_gps_logic.h
 * @brief Logic API for controlling GPS functionality via SIM4G AT commands.
 */

#include "data_manager_types.h" // Chứa định nghĩa gps_data_t (giả định)
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Callback function type to return asynchronous GPS data.
 */
typedef void (*sim4g_gps_data_callback_t)(const gps_data_t *gps_data);

/**
 * @brief Initializes the GPS logic task (worker task).
 */
esp_err_t sim4g_gps_logic_init(void);

/**
 * @brief Queues an asynchronous request to get the current GPS location.
 * @param callback The function to be called with the GPS data once obtained.
 */
esp_err_t sim4g_gps_logic_request_location(sim4g_gps_data_callback_t callback);

#ifdef __cplusplus
}
#endif

#endif // SIM4G_GPS_LOGIC_H
