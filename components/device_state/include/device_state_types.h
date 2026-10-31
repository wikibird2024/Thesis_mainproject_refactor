
#ifndef DEVICE_STATE_TYPES_H
#define DEVICE_STATE_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Maximum length for the alert phone number string (e.g.,
 * +849xxxxxxxx\0).
 */
#define DEVICE_STATE_PHONE_MAX_LEN 16

/**
 * @brief Data structure for GPS data.
 *
 * This struct is now defined here to make the device_state component
 * standalone.
 */
typedef struct {
  float latitude;
  float longitude;
  char timestamp[24];
  bool has_gps_fix;
} gps_location_t;

/**
 * @brief Data structure for 6-axis accelerometer and gyroscope sensor data.
 *
 * Units:
 * - Acceleration in g (gravitational force)
 * - Angular velocity in degrees/second
 * This type is used across modules like mpu6050 and fall_logic.
 */
typedef struct {
  float accel_x; ///< Acceleration along X-axis (g)
  float accel_y; ///< Acceleration along Y-axis (g)
  float accel_z; ///< Acceleration along Z-axis (g)
  float gyro_x;  ///< Rotation rate around X-axis (deg/s)
  float gyro_y;  ///< Rotation rate around Y-axis (deg/s)
  float gyro_z;  ///< Rotation rate around Z-axis (deg/s)
} imu_sample_t;

/**
 * @brief Data structure containing all device state.
 *
 * This serves as the Single Source of Truth for the entire system.
 * All modules get data from here to ensure consistency.
 */
typedef struct {
  // Basic Information
  char device_id[32];
  uint64_t timestamp_ms;

  // Sensor State
  bool fall_detected;

  // Connection State
  bool wifi_connected;
  bool mqtt_connected;
  bool sim_registered;

  // GPS Data
  gps_location_t gps_data;

  // Alert Configuration
  /**
   * @brief The phone number used for sending emergency SMS alerts.
   * Managed by device_state.
   */
  char alert_phone_number[DEVICE_STATE_PHONE_MAX_LEN]; ///< Emergency alert phone
                                                 ///< number

  // Add other data fields as needed
} device_state_t;

#ifdef __cplusplus
}
#endif

#endif // DEVICE_STATE_TYPES_H
