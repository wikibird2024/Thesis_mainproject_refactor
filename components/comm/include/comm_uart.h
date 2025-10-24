#ifndef COMM_UART_H
#define COMM_UART_H

#include "driver/uart.h"
#include "esp_err.h"

// Define a common result enum for communication operations
typedef enum {
  COMM_SUCCESS = 0,
  COMM_FAILURE,
  COMM_TIMEOUT,
  COMM_INVALID_PARAM,
  COMM_NOT_INITIALIZED,
  COMM_RESOURCE_BUSY
} comm_result_t;

/**
 * @brief Initializes the UART driver.
 *
 * @param uart_num The UART port number (UART_NUM_0, UART_NUM_1, etc.).
 * @param tx_pin The GPIO pin for UART transmission.
 * @param rx_pin The GPIO pin for UART reception.
 * @param baud_rate The baud rate for the UART communication.
 * @return ESP_OK on success, ESP_FAIL on failure.
 */
esp_err_t comm_uart_init(int uart_num, int tx_pin, int rx_pin, int baud_rate);

/**
 * @brief De-initializes the UART driver.
 *
 * @param uart_num The UART port number to de-initialize.
 * @return ESP_OK on success, ESP_FAIL on failure.
 */
esp_err_t comm_uart_deinit(int uart_num);

/**
 * @brief Sends a command string over UART and waits for a response.
 *
 * This function is blocking and thread-safe. It should be used for simple
 * request-response protocols.
 *
 * @param uart_num The UART port number.
 * @param command The command string to send.
 * @param response_buf Buffer to store the received response.
 * @param buf_size Size of the response buffer.
 * @param timeout_ms Timeout in milliseconds to wait for a response.
 * @return COMM_SUCCESS on successful reception, or an error code.
 */
comm_result_t comm_uart_send_command(int uart_num, const char *command,
                                     char *response_buf, size_t buf_size,
                                     int timeout_ms);

#endif // COMM_UART_H
