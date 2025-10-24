/**
 * @file mpu6050.c
 * @brief MPU6050 I2C driver for ESP32 – read accelerometer and gyroscope.
 */

#include "mpu6050.h"
#include "comm_i2c.h"
#include "data_manager_types.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h" // Thêm Kconfig

// Scale factors from datasheet
static const float ACCEL_SCALE_FACTOR = 16384.0f; // LSB/g
static const float GYRO_SCALE_FACTOR = 131.0f;    // LSB/(°/s)

#define COMBINE_BYTES(msb, lsb) ((int16_t)(((msb) << 8) | (lsb)))

// Define the TAG for this module's logs
static const char *TAG = "MPU6050";

/**
 * @brief Initialize MPU6050 by clearing the sleep bit.
 */
esp_err_t mpu6050_init(void) {
  ESP_LOGI(TAG, "Initializing MPU6050...");

  // Khởi tạo I2C trước khi giao tiếp với MPU6050
  esp_err_t err =
      comm_i2c_init(CONFIG_MPU6050_I2C_PORT_NUM, CONFIG_MPU6050_I2C_SDA_PIN,
                    CONFIG_MPU6050_I2C_SCL_PIN, CONFIG_MPU6050_I2C_CLOCK_SPEED);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "I2C initialization failed: %s", esp_err_to_name(err));
    return err;
  }

  // Đã sửa: Thêm tham số cổng I2C
  err = comm_i2c_write_byte(CONFIG_MPU6050_I2C_PORT_NUM, MPU6050_ADDR,
                            MPU6050_PWR_MGMT_1, 0x00);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "MPU6050 I2C init failed: %s", esp_err_to_name(err));
    return err;
  }

  ESP_LOGI(TAG, "MPU6050 initialized successfully.");
  return ESP_OK;
}

/**
 * @brief Deinitialize MPU6050 by setting sleep mode.
 */
esp_err_t mpu6050_deinit(void) {
  ESP_LOGI(TAG, "Putting MPU6050 into sleep mode...");

  // Đã sửa: Thêm tham số cổng I2C
  esp_err_t err =
      comm_i2c_write_byte(CONFIG_MPU6050_I2C_PORT_NUM, MPU6050_ADDR,
                          MPU6050_PWR_MGMT_1, 0x40); // Set sleep bit
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to write sleep mode: %s", esp_err_to_name(err));
    return err;
  }

  // De-initialize I2C sau khi hoàn tất
  comm_i2c_deinit(CONFIG_MPU6050_I2C_PORT_NUM);

  ESP_LOGI(TAG, "MPU6050 entered sleep mode.");
  return ESP_OK;
}

/**
 * @brief Read scaled accelerometer and gyroscope values.
 */
esp_err_t mpu6050_read_data(sensor_data_t *data) {
  if (data == NULL) {
    ESP_LOGE(TAG, "Null pointer passed to mpu6050_read_data");
    return ESP_ERR_INVALID_ARG;
  }

  uint8_t raw[14] = {0};

  // Đã sửa: Thêm tham số cổng I2C
  esp_err_t err = comm_i2c_read(CONFIG_MPU6050_I2C_PORT_NUM, MPU6050_ADDR,
                                MPU6050_ACCEL_XOUT_H, raw, sizeof(raw));
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "MPU6050 I2C read failed: %s", esp_err_to_name(err));
    return err;
  }

  data->accel_x = COMBINE_BYTES(raw[0], raw[1]) / ACCEL_SCALE_FACTOR;
  data->accel_y = COMBINE_BYTES(raw[2], raw[3]) / ACCEL_SCALE_FACTOR;
  data->accel_z = COMBINE_BYTES(raw[4], raw[5]) / ACCEL_SCALE_FACTOR;

  data->gyro_x = COMBINE_BYTES(raw[8], raw[9]) / GYRO_SCALE_FACTOR;
  data->gyro_y = COMBINE_BYTES(raw[10], raw[11]) / GYRO_SCALE_FACTOR;
  data->gyro_z = COMBINE_BYTES(raw[12], raw[13]) / GYRO_SCALE_FACTOR;

  ESP_LOGD(TAG, "Accel [g] X=%.2f Y=%.2f Z=%.2f", data->accel_x, data->accel_y,
           data->accel_z);
  ESP_LOGD(TAG, "Gyro  [°/s] X=%.2f Y=%.2f Z=%.2f", data->gyro_x, data->gyro_y,
           data->gyro_z);

  return ESP_OK;
}
