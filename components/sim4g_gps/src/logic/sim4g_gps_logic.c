/**
 * @file sim4g_gps_logic.c
 * @brief GPS logic component using SIM4G AT commands.
 */

#include "sim4g_gps_logic.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_at_table.h"
#include <stdlib.h>
#include <string.h>

static const char *TAG = "SIM4G_GPS_LOGIC";

typedef struct {
  sim4g_gps_location_callback_t callback;
} gps_request_t;

// Biến static quản lý tài nguyên
static QueueHandle_t s_gps_request_queue = NULL;
static TaskHandle_t s_gps_task_handle = NULL;

#define GPS_FIX_RETRY_COUNT 5
#define GPS_ENABLE_TIMEOUT_MS 5000
#define GPS_LOCATION_TIMEOUT_MS 1000
#define GPS_RETRY_DELAY_MS 1500

// Forward declarations
static void gps_logic_task(void *pvParameters);

/**
 * @brief Phân tích phản hồi từ module SIM (+QGPSLOC)
 */
static bool parse_gps_info_response(const char *response,
                                    gps_location_t *gps_data) {
  char *gps_start = strstr(response, "+QGPSLOC:");
  if (!gps_start)
    return false;

  gps_start += strlen("+QGPSLOC:");
  while (*gps_start == ' ')
    gps_start++;

  float lat, lon, alt;
  int fix_status;
  char time_buffer[32] = {0};

  // Parse format: <time>,<lat>,<lon>,<alt>,<fix_status>
  int items_read = sscanf(gps_start, "%31[^,],%f,%f,%f,%d", time_buffer, &lat,
                          &lon, &alt, &fix_status);

  if (items_read < 5) {
    ESP_LOGD(TAG, "GPS parse failed. Items read: %d", items_read);
    return false;
  }

  strncpy(gps_data->timestamp, time_buffer, sizeof(gps_data->timestamp) - 1);
  gps_data->latitude = lat;
  gps_data->longitude = lon;
  gps_data->has_gps_fix = (fix_status > 0);

  return true;
}

/**
 * @brief Khởi tạo GPS logic
 */
esp_err_t sim4g_gps_logic_init(void) {
  if (s_gps_request_queue != NULL)
    return ESP_OK;

  s_gps_request_queue = xQueueCreate(5, sizeof(gps_request_t));
  if (!s_gps_request_queue) {
    ESP_LOGE(TAG, "Failed to create queue");
    return ESP_FAIL;
  }

  if (xTaskCreate(gps_logic_task, "gps_logic", 4096, NULL, 5,
                  &s_gps_task_handle) != pdPASS) {
    ESP_LOGE(TAG, "Failed to create task");
    vQueueDelete(s_gps_request_queue);
    s_gps_request_queue = NULL;
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "GPS logic initialized.");
  return ESP_OK;
}

/**
 * @brief Giải phóng tài nguyên GPS logic (Sửa lỗi implicit declaration)
 */
esp_err_t sim4g_gps_logic_deinit(void) {
  if (s_gps_task_handle != NULL) {
    vTaskDelete(s_gps_task_handle);
    s_gps_task_handle = NULL;
  }

  if (s_gps_request_queue != NULL) {
    vQueueDelete(s_gps_request_queue);
    s_gps_request_queue = NULL;
  }

  ESP_LOGI(TAG, "GPS logic deinitialized.");
  return ESP_OK;
}

/**
 * @brief API gửi yêu cầu lấy tọa độ vào Queue
 */
esp_err_t sim4g_gps_logic_request_location(sim4g_gps_location_callback_t callback) {
  if (s_gps_request_queue == NULL)
    return ESP_ERR_INVALID_STATE;

  gps_request_t request = {.callback = callback};
  if (xQueueSend(s_gps_request_queue, &request, pdMS_TO_TICKS(100)) != pdPASS) {
    ESP_LOGE(TAG, "Queue full");
    return ESP_FAIL;
  }
  return ESP_OK;
}

/**
 * @brief Task xử lý yêu cầu
 */
static void gps_logic_task(void *pvParameters) {
  gps_request_t request;
  char response[256];

  while (1) {
    if (xQueueReceive(s_gps_request_queue, &request, portMAX_DELAY) == pdTRUE) {
      ESP_LOGI(TAG, "Processing GPS request...");

      gps_location_t gps_result = {0};
      bool fix_obtained = false;

      // 1. Bật GPS
      sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_ENABLE, response,
                          sizeof(response), GPS_ENABLE_TIMEOUT_MS);

      // 2. Vòng lặp lấy tọa độ (Retry loop)
      for (int i = 0; i < GPS_FIX_RETRY_COUNT; ++i) {
        esp_err_t err =
            sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_LOCATION, response,
                                sizeof(response), GPS_LOCATION_TIMEOUT_MS);

        if (err == ESP_OK && parse_gps_info_response(response, &gps_result)) {
          if (gps_result.has_gps_fix) {
            fix_obtained = true;
            break;
          }
        }
        ESP_LOGW(TAG, "Waiting for fix... (%d/%d)", i + 1, GPS_FIX_RETRY_COUNT);
        vTaskDelay(pdMS_TO_TICKS(GPS_RETRY_DELAY_MS));
      }

      // Xử lý biến fix_obtained để hết Warning và báo lỗi nếu thất bại
      if (fix_obtained) {
        ESP_LOGI(TAG, "GPS fix successful.");
      } else {
        ESP_LOGE(TAG, "GPS fix failed after retries.");
      }

      // 3. Tắt GPS để tiết kiệm năng lượng
      sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_DISABLE, response,
                          sizeof(response), GPS_ENABLE_TIMEOUT_MS);

      // 4. Trả kết quả về Callback
      if (request.callback) {
        request.callback(&gps_result);
      }
    }
  }
}
