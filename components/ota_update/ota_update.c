/**
 * @file ota_update.c
 * @brief OTA download with esp_https_ota and app confirm/rollback.
 */

#include "ota_update.h"

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "OTA_UPDATE";

static bool                         s_is_running = false;
static ota_update_failed_callback_t s_on_failed  = NULL;

// -----------------------------------------------------------------------------
// Confirm / rollback of the running app
// -----------------------------------------------------------------------------

bool ota_update_is_app_pending(void)
{
    esp_ota_img_states_t state;
    const esp_partition_t *running = esp_ota_get_running_partition();

    if (esp_ota_get_state_partition(running, &state) != ESP_OK) {
        return false; // No OTA state (e.g. flashed by USB): nothing to confirm
    }
    return state == ESP_OTA_IMG_PENDING_VERIFY;
}

esp_err_t ota_update_confirm_app(void)
{
    esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "App %s confirmed.", esp_app_get_description()->version);
    } else {
        ESP_LOGE(TAG, "Confirm failed: %s", esp_err_to_name(err));
    }
    return err;
}

void ota_update_reject_app(void)
{
    ESP_LOGE(TAG, "App %s rejected. Going back to the previous app.", esp_app_get_description()->version);
    esp_err_t err = esp_ota_mark_app_invalid_rollback_and_reboot();
    // Only reached when there is no previous app to boot
    ESP_LOGE(TAG, "Rollback not possible: %s", esp_err_to_name(err));
}

// -----------------------------------------------------------------------------
// Download
// -----------------------------------------------------------------------------

/* Accept only "major.minor.patch" versions, and only a newer one. */
static esp_err_t check_version_is_newer(const char *new_version)
{
    const char *running_version = esp_app_get_description()->version;
    int new_part[3];
    int running_part[3];

    if (sscanf(new_version, "%d.%d.%d", &new_part[0], &new_part[1], &new_part[2]) != 3 ||
        sscanf(running_version, "%d.%d.%d", &running_part[0], &running_part[1], &running_part[2]) != 3) {
        ESP_LOGE(TAG, "Version not in major.minor.patch form: new '%s', running '%s'", new_version, running_version);
        return ESP_ERR_INVALID_VERSION;
    }

    for (int i = 0; i < 3; i++) {
        if (new_part[i] != running_part[i]) {
            if (new_part[i] > running_part[i]) {
                return ESP_OK;
            }
            break;
        }
    }
    ESP_LOGW(TAG, "Image %s is not newer than running %s. Skipped.", new_version, running_version);
    return ESP_ERR_INVALID_VERSION;
}

static esp_err_t download_and_install(const char *url)
{
    esp_http_client_config_t http_config = {
        .url               = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms        = CONFIG_OTA_UPDATE_HTTP_TIMEOUT_MS,
        .keep_alive_enable = true,
    };
    esp_https_ota_config_t ota_config = {
        .http_config = &http_config,
    };

    esp_https_ota_handle_t ota_handle = NULL;
    esp_err_t err = esp_https_ota_begin(&ota_config, &ota_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Download start failed: %s", esp_err_to_name(err));
        return err;
    }

    esp_app_desc_t new_app;
    err = esp_https_ota_get_img_desc(ota_handle, &new_app);
    if (err == ESP_OK) {
        err = check_version_is_newer(new_app.version);
    }

    while (err == ESP_OK) {
        err = esp_https_ota_perform(ota_handle);
        if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
            break;
        }
    }

    if (err == ESP_OK && !esp_https_ota_is_complete_data_received(ota_handle)) {
        ESP_LOGE(TAG, "Image not fully received.");
        err = ESP_ERR_INVALID_SIZE;
    }

    if (err != ESP_OK) {
        esp_https_ota_abort(ota_handle);
        return err;
    }

    // Checks the image and sets it as the next boot slot
    err = esp_https_ota_finish(ota_handle);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "App %s installed.", new_app.version);
    } else {
        ESP_LOGE(TAG, "Image check failed: %s", esp_err_to_name(err));
    }
    return err;
}

static void ota_update_task(void *param)
{
    char *url = param;

    ESP_LOGI(TAG, "Update from %s", url);
    esp_err_t err = download_and_install(url);
    free(url);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Rebooting into the new app...");
        vTaskDelay(pdMS_TO_TICKS(1000)); // Let the log line go out
        esp_restart();
    }

    if (s_on_failed != NULL) {
        s_on_failed(err);
    }
    s_is_running = false;
    vTaskDelete(NULL);
}

esp_err_t ota_update_start(const char *url, ota_update_failed_callback_t on_failed)
{
    if (url == NULL || *url == '\0') {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_is_running) {
        ESP_LOGW(TAG, "Update already running.");
        return ESP_ERR_INVALID_STATE;
    }
    if (ota_update_is_app_pending()) {
        // The running app must pass its self-test before the next update
        ESP_LOGW(TAG, "Running app not confirmed yet. Update refused.");
        return ESP_ERR_INVALID_STATE;
    }

    char *url_copy = strdup(url);
    if (url_copy == NULL) {
        return ESP_ERR_NO_MEM;
    }

    s_on_failed  = on_failed;
    s_is_running = true;
    if (xTaskCreate(ota_update_task, "OtaUpdate", CONFIG_OTA_UPDATE_TASK_STACK_SIZE, url_copy, CONFIG_OTA_UPDATE_TASK_PRIORITY, NULL) != pdPASS) {
        free(url_copy);
        s_is_running = false;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
