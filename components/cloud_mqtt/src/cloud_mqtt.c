#include "cloud_mqtt.h"
#include "device_state.h"
#include "esp_log.h"
#include "json_payload.h"
#include "mqtt_client.h"
#include "sdkconfig.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "CLOUD_MQTT";

static esp_mqtt_client_handle_t s_mqtt_client = NULL;

// The Adafruit IO root CA certificate is embedded at build time.
extern const uint8_t
    adafruitio_root_ca_pem_start[] asm("_binary_adafruitio_root_ca_pem_start");

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
  esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
  switch (event->event_id) {
  case MQTT_EVENT_CONNECTED:
    ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
    device_state_set_mqtt_connected(true);
    break;
  case MQTT_EVENT_DISCONNECTED:
    ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
    device_state_set_mqtt_connected(false);
    break;
  case MQTT_EVENT_PUBLISHED:
    ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
    break;
  case MQTT_EVENT_DATA:
    ESP_LOGI(TAG, "MQTT_EVENT_DATA. Topic: %.*s, Data: %.*s", event->topic_len,
             event->topic, event->data_len, event->data);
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

esp_err_t cloud_mqtt_init(void) {
  if (s_mqtt_client != NULL) {
    ESP_LOGW(TAG, "MQTT client already initialized.");
    return ESP_OK;
  }

  const esp_mqtt_client_config_t mqtt_cfg = {
      .broker =
          {
              .address.uri = CONFIG_CLOUD_MQTT_BROKER_URI,
              .address.port = CONFIG_CLOUD_MQTT_BROKER_PORT,
              .verification.certificate =
                  (const char *)adafruitio_root_ca_pem_start,
          },
      .credentials =
          {
              .username = CONFIG_CLOUD_MQTT_USERNAME,
              .authentication = {.password = CONFIG_CLOUD_MQTT_PASSWORD},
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

esp_err_t cloud_mqtt_deinit(void) {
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
  device_state_set_mqtt_connected(false); // Update MQTT status
  ESP_LOGI(TAG, "MQTT client de-initialized successfully.");
  return ESP_OK;
}

esp_mqtt_client_handle_t cloud_mqtt_get_client(void) { return s_mqtt_client; }

// New API functions to publish to specific topics
esp_err_t cloud_mqtt_publish_status(const char *payload) {
  if (s_mqtt_client == NULL) {
    ESP_LOGE(TAG, "MQTT client not initialized");
    return ESP_ERR_INVALID_STATE;
  }
  int msg_id = esp_mqtt_client_publish(
      s_mqtt_client, CONFIG_CLOUD_MQTT_STATUS_TOPIC, payload, 0, 0, 0);
  if (msg_id == -1) {
    ESP_LOGE(TAG, "Failed to publish status message");
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t cloud_mqtt_publish_alert(const char *payload) {
  if (s_mqtt_client == NULL) {
    ESP_LOGE(TAG, "MQTT client not initialized");
    return ESP_ERR_INVALID_STATE;
  }
  int msg_id = esp_mqtt_client_publish(
      s_mqtt_client, CONFIG_CLOUD_MQTT_ALERT_TOPIC, payload, 0, 1, 0);
  if (msg_id == -1) {
    ESP_LOGE(TAG, "Failed to publish alert message");
    return ESP_FAIL;
  }
  return ESP_OK;
}
