

#ifndef FALL_LOGIC_H
#define FALL_LOGIC_H

#include "data_manager_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Fall detection state machine states.
 */
typedef enum {
  FALL_LOGIC_STATE_NORMAL,    ///< No abnormal motion detected
  FALL_LOGIC_STATE_LOW_G,     ///< Free-fall (low acceleration)
  FALL_LOGIC_STATE_HIGH_G,    ///< Impact detected (high acceleration)
  FALL_LOGIC_STATE_NO_MOTION, ///< Inactivity after impact
  FALL_LOGIC_STATE_CONFIRMED, ///< Confirmed fall detected
} fall_logic_state_t;

/**
 * @brief Initializes the fall detection component.
 * @return
 * - ESP_OK on success
 * - ESP_FAIL or other esp_err_t codes on error
 */
esp_err_t fall_logic_init(void);

/**
 * @brief Core function to evaluate fall detection state.
 *
 * This function applies the fall detection algorithm. It takes the latest
 * sensor data and the current state as input, and returns the updated state.
 *
 * @param[in] data Pointer to latest sensor data (accelerometer, gyroscope,
 * etc.)
 * @param[in] current_state Current state of the fall detection state machine
 * @return New state after processing the input data
 */
fall_logic_state_t fall_logic_check(const sensor_data_t *data,
                                    fall_logic_state_t current_state);

#ifdef __cplusplus
}
#endif

#endif // FALL_LOGIC_H

#ifndef FALL_LOGIC_H
#define FALL_LOGIC_H

#include "data_manager_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Fall detection state machine states.
 */
typedef enum {
  FALL_LOGIC_STATE_NORMAL,    ///< No abnormal motion detected
  FALL_LOGIC_STATE_LOW_G,     ///< Free-fall (low acceleration)
  FALL_LOGIC_STATE_HIGH_G,    ///< Impact detected (high acceleration)
  FALL_LOGIC_STATE_NO_MOTION, ///< Inactivity after impact
  FALL_LOGIC_STATE_CONFIRMED, ///< Confirmed fall detected
} fall_logic_state_t;

/**
 * @brief Initializes the fall detection component.
 * @return
 * - ESP_OK on success
 * - ESP_FAIL or other esp_err_t codes on error
 */
esp_err_t fall_logic_init(void);

/**
 * @brief Core function to evaluate fall detection state.
 *
 * This function applies the fall detection algorithm. It takes the latest
 * sensor data and the current state as input, and returns the updated state.
 *
 * @param[in] data Pointer to latest sensor data (accelerometer, gyroscope,
 * etc.)
 * @param[in] current_state Current state of the fall detection state machine
 * @return New state after processing the input data
 */
fall_logic_state_t fall_logic_check(const sensor_data_t *data,
                                    fall_logic_state_t current_state);

#ifdef __cplusplus
}
#endif

#endif // FALL_LOGIC_H
