#ifndef SIM4G_NETWORK_LOGIC_H
#define SIM4G_NETWORK_LOGIC_H

/**
 * @file sim4g_network_logic.h
 * @brief Internal network logic API for APN configuration and SMS sending.
 */

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Callback for SMS result.
 */
typedef void (*sim4g_network_sms_callback_t)(bool success);

/**
 * @brief Initializes the network logic worker task and queue.
 */
esp_err_t sim4g_network_logic_init(void);

/**
 * @brief De-initializes the network logic, cleaning up tasks and queues.
 * @note Đây là hàm bạn cần thêm để sửa lỗi "implicit declaration".
 */
esp_err_t sim4g_network_logic_deinit(void);

/**
 * @brief Queues a request to configure APN asynchronously.
 */
esp_err_t sim4g_network_logic_configure_apn(const char *apn);

/**
 * @brief Queues an asynchronous request to send SMS.
 * @param callback The function called upon SMS transmission completion.
 */
esp_err_t sim4g_network_logic_send_sms(const char *phone_number,
                                       const char *message,
                                       sim4g_network_sms_callback_t callback);

#ifdef __cplusplus
}
#endif

#endif // SIM4G_NETWORK_LOGIC_H
