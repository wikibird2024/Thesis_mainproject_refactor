#include "user_mqtt.h"
#include "data_manager.h"
#include "esp_log.h"
#include "json_wrapper.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "USER_MQTT";

static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static user_mqtt_message_callback_t s_ota_command_callback = NULL;

// The Adafruit IO root CA certificate is embedded at build time.
extern const uint8_t
    adafruitio_root_ca_pem_start[] asm("_binary_adafruitio_root_ca_pem_start");

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
  esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
  switch (event->event_id) {
  case MQTT_EVENT_CONNECTED:
    ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
    data_manager_set_mqtt_status(true);
    if (CONFIG_USER_MQTT_OTA_TOPIC[0] != '\0') {
      esp_mqtt_client_subscribe(s_mqtt_client, CONFIG_USER_MQTT_OTA_TOPIC, 1);
    }
    break;
  case MQTT_EVENT_DISCONNECTED:
    ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
    data_manager_set_mqtt_status(false);
    break;
  case MQTT_EVENT_PUBLISHED:
    ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
    break;
  case MQTT_EVENT_DATA:
    ESP_LOGI(TAG, "MQTT_EVENT_DATA. Topic: %.*s, Data: %.*s", event->topic_len,
             event->topic, event->data_len, event->data);
    // OTA command: payload is the firmware URL (only whole, unsplit messages)
    if (s_ota_command_callback != NULL &&
        event->topic_len == (int)strlen(CONFIG_USER_MQTT_OTA_TOPIC) &&
        strncmp(event->topic, CONFIG_USER_MQTT_OTA_TOPIC, event->topic_len) ==
            0 &&
        event->data_len == event->total_data_len) {
      s_ota_command_callback(event->data, event->data_len);
    }
    break;
  case MQTT_EVENT_ERROR:
    ESP_LOGE(TAG, "MQTT_EVENT_ERROR");
    if (event->error_handle->esp_tls_stack_err != 0) {
      ESP_LOGE(TAG, "TLS stack error: %d",
               event->error_handle->esp_tls_stack_err);
    }
    break;
  default:
    ESP_LOGI(TAG, "Other MQTT event id: %d", event->event_id);
    break;
  }
}

esp_err_t user_mqtt_init(void) {
  if (s_mqtt_client != NULL) {
    ESP_LOGW(TAG, "MQTT client already initialized.");
    return ESP_OK;
  }

  const esp_mqtt_client_config_t mqtt_cfg = {
      .broker =
          {
              .address.uri = CONFIG_USER_MQTT_BROKER_URI,
              .address.port = CONFIG_USER_MQTT_BROKER_PORT,
              .verification.certificate =
                  (const char *)adafruitio_root_ca_pem_start,
          },
      .credentials =
          {
              .username = CONFIG_USER_MQTT_USERNAME,
              .authentication = {.password = CONFIG_USER_MQTT_PASSWORD},
          },
      .session = {.last_will = {
                      .topic = "last_will_topic",
                      .msg = "Disconnected",
                      .qos = 1,
                      .retain = 1,
                  }}};

  s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
  if (s_mqtt_client == NULL) {
    ESP_LOGE(TAG, "Failed to initialize MQTT client");
    return ESP_FAIL;
  }

  esp_err_t err = esp_mqtt_client_register_event(
      s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to register MQTT event handler");
    esp_mqtt_client_destroy(s_mqtt_client); // Cleanup on failure
    s_mqtt_client = NULL;
    return err;
  }

  return esp_mqtt_client_start(s_mqtt_client);
}

esp_err_t user_mqtt_deinit(void) {
  if (s_mqtt_client == NULL) {
    ESP_LOGW(TAG, "MQTT client not initialized.");
    return ESP_OK;
  }

  // Stopp client, unregister events and destroy client
  esp_err_t err = esp_mqtt_client_stop(s_mqtt_client);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to stop MQTT client: %s", esp_err_to_name(err));
  }

  err = esp_mqtt_client_destroy(s_mqtt_client);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to destroy MQTT client: %s", esp_err_to_name(err));
  }

  s_mqtt_client = NULL;
  data_manager_set_mqtt_status(false); // Update MQTT status
  ESP_LOGI(TAG, "MQTT client de-initialized successfully.");
  return ESP_OK;
}

esp_mqtt_client_handle_t user_mqtt_get_client(void) { return s_mqtt_client; }

void user_mqtt_set_ota_command_callback(user_mqtt_message_callback_t callback) {
  s_ota_command_callback = callback;
}

// New API functions to publish to specific topics
esp_err_t user_mqtt_publish_status(const char *payload) {
  if (s_mqtt_client == NULL) {
    ESP_LOGE(TAG, "MQTT client not initialized");
    return ESP_ERR_INVALID_STATE;
  }
  int msg_id = esp_mqtt_client_publish(
      s_mqtt_client, CONFIG_USER_MQTT_STATUS_TOPIC, payload, 0, 0, 0);
  if (msg_id == -1) {
    ESP_LOGE(TAG, "Failed to publish status message");
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t user_mqtt_publish_alert(const char *payload) {
  if (s_mqtt_client == NULL) {
    ESP_LOGE(TAG, "MQTT client not initialized");
    return ESP_ERR_INVALID_STATE;
  }
  int msg_id = esp_mqtt_client_publish(
      s_mqtt_client, CONFIG_USER_MQTT_ALERT_TOPIC, payload, 0, 1, 0);
  if (msg_id == -1) {
    ESP_LOGE(TAG, "Failed to publish alert message");
    return ESP_FAIL;
  }
  return ESP_OK;
}
