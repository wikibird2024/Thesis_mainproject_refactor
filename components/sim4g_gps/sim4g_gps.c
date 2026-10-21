// sim4g_gps.c - Component API Implementation

#include "sim4g_gps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_gps_logic.h"
#include "sim4g_network_logic.h"
#include <string.h>

static const char *TAG = "SIM4G_GPS_API";

// State flag: Ensures component is initialized only once
static bool sim4g_is_initialized = false;

// Forward declaration for cleanup logic
esp_err_t sim4g_gps_deinit(void);

// -----------------------------------------------------------------------------
// Initialization
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_init(void)
{
    // Check state: Prevent re-initialization
    if (sim4g_is_initialized) {
        ESP_LOGW(TAG, "Component is already initialized.");
        return ESP_OK;
    }

    ESP_LOGD(TAG, "Starting SIM4G GPS component initialization...");
    esp_err_t err;

    // 1. Initialize AT Driver (Lowest Layer)
    err = sim4g_at_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SIM4G AT driver initialization failed: %s.", esp_err_to_name(err));
        return err;
    }

    // 2. Initialize Network Logic
    err = sim4g_network_logic_init();
    if (err != ESP_OK) {
        ESP_LOGE(
            TAG,
            "SIM4G network logic initialization failed: %s. Initiating rollback.",
            esp_err_to_name(err));
        // ROLLBACK: Cleanup Layer 1
        sim4g_at_deinit();
        return err;
    }

    // 3. Initialize GPS Logic
    err = sim4g_gps_logic_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG,
                 "SIM4G GPS logic initialization failed: %s. Initiating rollback.",
                 esp_err_to_name(err));
        // ROLLBACK: Cleanup Layers 1 and 2
        sim4g_network_logic_deinit();
        sim4g_at_deinit();
        return err;
    }

    sim4g_is_initialized = true; // Set state flag to TRUE upon success
    ESP_LOGI(TAG, "SIM4G GPS component initialized successfully.");
    return ESP_OK;
}

// -----------------------------------------------------------------------------
// De-initialization
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_deinit(void)
{
    if (!sim4g_is_initialized) {
        ESP_LOGI(TAG, "Component is not initialized or already deinitialized.");
        return ESP_OK;
    }

    // De-initialize in reverse order (3 -> 2 -> 1)
    ESP_LOGD(TAG, "Starting SIM4G GPS component deinitialization...");

    // 1. GPS Logic
    sim4g_gps_logic_deinit();

    // 2. Network Logic
    sim4g_network_logic_deinit();

    // 3. AT Driver
    sim4g_at_deinit();

    sim4g_is_initialized = false; // Reset state flag
    ESP_LOGI(TAG, "SIM4G GPS component deinitialized successfully.");
    return ESP_OK;
}

// -----------------------------------------------------------------------------
// GPS API
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_request_location(sim4g_gps_data_callback_t callback)
{
    if (!sim4g_is_initialized) {
        ESP_LOGE(TAG, "Component not initialized. Cannot request location.");
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG,
             "API received request for GPS location. Passing to logic layer.");

    esp_err_t err = sim4g_gps_logic_request_location(callback);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "API failed to queue GPS request to logic layer: %s.", esp_err_to_name(err));
    } else {
        ESP_LOGD(TAG, "API successfully passed GPS request to logic layer.");
    }

    return err;
}

// -----------------------------------------------------------------------------
// SMS API
// -----------------------------------------------------------------------------
esp_err_t sim4g_gps_send_sms(const char *phone_number, const char *message, sim4g_network_sms_callback_t callback)
{

    if (!sim4g_is_initialized) {
        ESP_LOGE(TAG, "Component not initialized. Cannot send SMS.");
        return ESP_ERR_INVALID_STATE;
    }

    // 1. Basic Input Validation
    if (!phone_number || strlen(phone_number) == 0) {
        ESP_LOGW(TAG, "SMS not sent, phone number is NULL or empty.");
        return ESP_ERR_INVALID_ARG;
    }

    // 2. Delegate call to Network Logic Layer
    ESP_LOGI(TAG,
             "API received request to send SMS to %s. Passing to network logic.",
             phone_number);
    ESP_LOGD(TAG, "Attempting to send SMS: '%.50s...'", message);

    esp_err_t err = sim4g_network_logic_send_sms(phone_number, message, callback);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "API failed to queue SMS send request: %s.", esp_err_to_name(err));
    } else {
        ESP_LOGD(TAG, "API successfully passed SMS request to logic layer.");
    }

    return err;
}
