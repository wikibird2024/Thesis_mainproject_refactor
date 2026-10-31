#ifndef COMM_I2C_H
#define COMM_I2C_H

#include "driver/i2c.h"
#include "esp_err.h"

/**
 * @brief Initializes the I2C master driver.
 * @param i2c_port_num The I2C port number (e.g., I2C_NUM_0, I2C_NUM_1).
 * @param sda_pin The GPIO pin for the I2C SDA line.
 * @param scl_pin The GPIO pin for the I2C SCL line.
 * @param clk_speed The clock speed for the I2C communication in Hz.
 * @return ESP_OK on success.
 */
esp_err_t comm_i2c_init(i2c_port_t i2c_port_num, int sda_pin, int scl_pin,
                        uint32_t clk_speed);

/**
 * @brief De-initializes the I2C driver.
 * @param i2c_port_num The I2C port number to de-initialize.
 */
void comm_i2c_deinit(i2c_port_t i2c_port_num);

/**
 * @brief Writes a single byte to an I2C device register.
 * @param i2c_port_num The I2C port number.
 * @param device_addr The 7-bit I2C slave address.
 * @param reg_addr The register address to write to.
 * @param data The byte data to write.
 * @return ESP_OK on success.
 */
esp_err_t comm_i2c_write_byte(i2c_port_t i2c_port_num, uint8_t device_addr,
                              uint8_t reg_addr, uint8_t data);

/**
 * @brief Reads multiple bytes from an I2C device.
 * @param i2c_port_num The I2C port number.
 * @param device_addr The 7-bit I2C slave address.
 * @param reg_addr The register address to start reading from.
 * @param data Pointer to the buffer to store read data.
 * @param len The number of bytes to read.
 * @return ESP_OK on success.
 */
esp_err_t comm_i2c_read(i2c_port_t i2c_port_num, uint8_t device_addr,
                        uint8_t reg_addr, uint8_t *data, size_t len);

#endif // COMM_I2C_H
