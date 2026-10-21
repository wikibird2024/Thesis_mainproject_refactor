/**
 * @file ota_update.h
 * @brief Firmware update over the air (OTA) and rollback of a bad update.
 *
 * Flash has two app slots (ota_0, ota_1, see partitions.csv). A new app is
 * written to the slot that is not running, then the device reboots into it.
 * On its first boot the new app is "pending": the app must run its self-test
 * and call ota_update_confirm_app(). If it calls ota_update_reject_app() or
 * resets before confirming, the bootloader goes back to the previous app.
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Called when an update started with ota_update_start() fails.
 *
 * Runs in the OTA task. On success there is no call: the device reboots.
 *
 * @param reason Error code, e.g. ESP_ERR_INVALID_VERSION if the image is not
 *               newer than the running app.
 */
typedef void (*ota_update_failed_callback_t)(esp_err_t reason);

/**
 * @brief Tell whether the running app is a new update not yet confirmed.
 *
 * @return true on the first boot after an update (self-test needed),
 *         false for an app that is already confirmed or was flashed by USB.
 */
bool ota_update_is_app_pending(void);

/**
 * @brief Keep the running app: the self-test passed, cancel the rollback.
 *
 * @return ESP_OK on success, an error code otherwise.
 */
esp_err_t ota_update_confirm_app(void);

/**
 * @brief Drop the running app and reboot into the previous one.
 *
 * Does not return if a previous app exists. Returns only if there is
 * nothing to go back to.
 */
void ota_update_reject_app(void);

/**
 * @brief Download a new app in a background task, then reboot into it.
 *
 * Only an image with a newer version (version.txt, "major.minor.patch") is
 * accepted, so a retained or repeated command does not re-flash the device.
 *
 * @param url       HTTPS link to the app image (build/fall_detector.bin).
 * @param on_failed Called if the update fails. May be NULL.
 * @return ESP_OK if the download task started,
 *         ESP_ERR_INVALID_STATE if an update is already running,
 *         ESP_ERR_INVALID_ARG or ESP_ERR_NO_MEM otherwise.
 */
esp_err_t ota_update_start(const char *url, ota_update_failed_callback_t on_failed);

#ifdef __cplusplus
}
#endif
