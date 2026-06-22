#ifndef COMM_GPIO_H
#define COMM_GPIO_H

#include "driver/gpio.h"
#include "esp_err.h"

/**
 * @brief Initializes a GPIO pin as a digital output.
 * @param gpio_pin The GPIO pin number to configure.
 * @return ESP_OK on success.
 */
esp_err_t comm_gpio_set_output(int gpio_pin);

/**
 * @brief Initializes a GPIO pin as a digital input.
 * @param gpio_pin The GPIO pin number to configure.
 * @return ESP_OK on success.
 */
esp_err_t comm_gpio_set_input(int gpio_pin);

/**
 * @brief Sets the output level of a GPIO pin.
 * @param gpio_pin The GPIO pin number.
 * @param level The output level to set (0 or 1).
 */
void comm_gpio_set_level(int gpio_pin, uint32_t level);

/**
 * @brief De-initializes and resets a GPIO pin.
 * @param gpio_pin The GPIO pin number to reset.
 */
void comm_gpio_deinit(int gpio_pin);

#endif // COMM_GPIO_H
