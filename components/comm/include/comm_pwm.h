#ifndef COMM_PWM_H
#define COMM_PWM_H

#include "driver/ledc.h" // Necessary for ledc_channel_t
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes a PWM channel on a specific GPIO pin and frequency.
 * @param pin The GPIO pin to use for the PWM signal.
 * @param freq The frequency of the PWM signal in Hz.
 * @param channel_out A pointer to an ledc_channel_t variable to store the newly
 * allocated channel number.
 * @return ESP_OK on success, ESP_FAIL on failure.
 */
esp_err_t comm_pwm_init(int pin, int freq, ledc_channel_t *channel_out);

/**
 * @brief De-initializes a specific PWM channel.
 * @param channel The LEDC channel to de-initialize.
 * @return ESP_OK on success, or an error code.
 */
esp_err_t comm_pwm_deinit(ledc_channel_t channel);

/**
 * @brief Sets the duty cycle for a specific PWM channel.
 * @param channel The LEDC channel to modify.
 * @param duty_percent The duty cycle in percent (0-100).
 * @return ESP_OK on success, or an error code.
 */
esp_err_t comm_pwm_set_duty_cycle(ledc_channel_t channel, int duty_percent);

/**
 * @brief Stops the PWM signal on a specific channel.
 * @param channel The LEDC channel to stop.
 * @return ESP_OK on success, or an error code.
 */
esp_err_t comm_pwm_stop(ledc_channel_t channel);

#ifdef __cplusplus
}
#endif

#endif // COMM_PWM_H
