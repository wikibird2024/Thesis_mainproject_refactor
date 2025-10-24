/**
 * @file sim4g_gps_logic.c
 * @brief GPS logic component using SIM4G AT commands.
 *
 * Handles GPS requests, manages GPS state, parses location responses,
 * and invokes user callbacks with GPS data.
 */

#include "sim4g_gps_logic.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sim4g_at.h"
#include "sim4g_at_table.h"
#include <stdlib.h> // Cần cho strtod/strtol (cách parse an toàn hơn)
#include <string.h>

static const char *TAG = "SIM4G_GPS_LOGIC";

// GPS request struct
typedef struct {
  sim4g_gps_data_callback_t callback;
} gps_request_t;

// Queue handle
static QueueHandle_t s_gps_request_queue = NULL;

#define GPS_FIX_RETRY_COUNT 5
// ⚠️ FIX 2: Loại bỏ pdMS_TO_TICKS khỏi #define
#define GPS_ENABLE_TIMEOUT_MS 5000   // Đã tăng timeout lên 5s cho khởi động GPS
#define GPS_LOCATION_TIMEOUT_MS 1000 // Lệnh lấy vị trí nên nhanh
#define GPS_RETRY_DELAY_MS 1500      // Độ trễ giữa các lần retry

// Forward declarations
static void gps_logic_task(void *pvParameters);

/**
 * @brief Phân tích phản hồi GPS từ SIM4G.
 * Format giả định cho +QGPSLOC:
 * <UTC>,<lat>,<lon>,<hdop>,<alt>,<fix_status>,<cog>,<speed>,<date> (Thực tế của
 * Quectel là:
 * <time>,<lat>,<lon>,<alt>,<fix>,<hdp>,<vdop>,<cog>,<speed>,<date>,<num_sats>)
 * Sử dụng format an toàn nhất cho sscanf: %f,%f,%*f,%d
 */
static bool parse_gps_info_response(const char *response,
                                    gps_data_t *gps_data) {
  char *gps_start = strstr(response, "+QGPSLOC:");
  if (!gps_start) {
    ESP_LOGD(TAG, "Response does not contain +QGPSLOC: tag.");
    return false;
  }

  // Tiến tới sau tag
  gps_start += strlen("+QGPSLOC:");

  // Bỏ qua khoảng trắng
  while (*gps_start == ' ') {
    gps_start++;
  }

  // <time>,<lat>,<lon>,<alt>,<fix_status>,...
  // Chúng ta chỉ cần time, lat, lon, fix_status
  float lat, lon, alt;
  int fix_status;
  char time_buffer[32] = {0}; // Buffer cho timestamp

  // ⚠️ FIX 5: Sửa lỗi sscanf - Chỉ lấy các giá trị cần thiết và sử dụng format
  // tương ứng Format giả định (chỉ lấy 5 item đầu)
  int items_read = sscanf(gps_start, "%31[^,],%f,%f,%f,%d", time_buffer, &lat,
                          &lon, &alt, &fix_status);

  if (items_read < 5) {
    ESP_LOGD(TAG, "GPS parse failed. Items read: %d", items_read);
    return false;
  }

  // Copy timestamp
  strncpy(gps_data->timestamp, time_buffer, sizeof(gps_data->timestamp) - 1);

  // Lưu tọa độ
  gps_data->latitude = lat;
  gps_data->longitude = lon;

  // ⚠️ FIX 5: Logic kiểm tra fix status phải tách biệt với lỗi parse
  if (fix_status > 0) { // fix_status > 0 (1, 2,...) nghĩa là có fix
    gps_data->has_gps_fix = true;
    ESP_LOGI(TAG, "Parsed GPS data: Lat=%.6f, Lon=%.6f, Fix=%d", lat, lon,
             fix_status);
  } else { // fix_status == 0 nghĩa là chưa có fix
    gps_data->has_gps_fix = false;
    ESP_LOGD(TAG, "Parsed GPS data, but no fix yet (status=%d).", fix_status);
  }

  return true;
}

/**
 * @brief Khởi tạo GPS logic component.
 */
esp_err_t sim4g_gps_logic_init(void) {
  // Kích thước queue nhỏ (5) là hợp lý cho các yêu cầu không thường xuyên như
  // Fall Alert
  s_gps_request_queue = xQueueCreate(5, sizeof(gps_request_t));
  if (!s_gps_request_queue) {
    ESP_LOGE(TAG, "Failed to create GPS request queue.");
    return ESP_FAIL;
  }

  // Kích thước stack 4096 là tối thiểu cho Task gọi AT commands
  if (xTaskCreate(gps_logic_task, "gps_logic_task", 4096, NULL, 5, NULL) !=
      pdPASS) {
    ESP_LOGE(TAG, "Failed to create GPS logic task.");
    vQueueDelete(s_gps_request_queue);
    return ESP_FAIL;
  }

  ESP_LOGI(TAG, "GPS logic initialized.");
  return ESP_OK;
}

/**
 * @brief Gửi yêu cầu lấy tọa độ GPS.
 */
esp_err_t sim4g_gps_logic_request_location(sim4g_gps_data_callback_t callback) {
  gps_request_t request = {.callback = callback};
  // Timeout 100ms cho queue send là hợp lý
  if (xQueueSend(s_gps_request_queue, &request, pdMS_TO_TICKS(100)) != pdPASS) {
    ESP_LOGE(TAG, "Failed to queue GPS request, queue is full or blocked.");
    return ESP_FAIL;
  }
  return ESP_OK;
}

/**
 * @brief Task nền xử lý yêu cầu GPS.
 */
static void gps_logic_task(void *pvParameters) {
  gps_request_t request;
  char response[256]; // Giảm kích thước buffer nếu SIM4G_AT_MAX_RESPONSE_LEN
                      // quá lớn

  while (1) {
    // Chờ yêu cầu mới
    if (xQueueReceive(s_gps_request_queue, &request, portMAX_DELAY) == pdTRUE) {
      ESP_LOGI(TAG, "Processing GPS location request.");

      gps_data_t gps_data = {0};
      esp_err_t err = ESP_FAIL;
      bool fix_obtained = false;

      // 1. Bật GPS
      // ⚠️ FIX 3: Sử dụng hằng số Milliseconds (MS)
      err = sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_ENABLE_ID, response,
                                sizeof(response), GPS_ENABLE_TIMEOUT_MS);
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable GPS. Error: %s", esp_err_to_name(err));
        goto cleanup_and_callback;
      }

      // 2. Lấy tọa độ, retry nếu chưa có fix
      for (int i = 0; i < GPS_FIX_RETRY_COUNT; ++i) {
        // ⚠️ FIX 3: Sử dụng hằng số Milliseconds (MS)
        err = sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_LOCATION_ID, response,
                                  sizeof(response), GPS_LOCATION_TIMEOUT_MS);

        if (err == ESP_OK) {
          if (parse_gps_info_response(response, &gps_data) &&
              gps_data.has_gps_fix) {
            ESP_LOGI(TAG, "GPS fix successful after %d attempts.", i + 1);
            fix_obtained = true;
            break;
          }
        } else {
          ESP_LOGE(TAG, "GPSLOC command failed: %s", esp_err_to_name(err));
          // Có thể thử lại nếu lỗi không phải là lỗi nghiêm trọng
        }

        // Log và Delay chỉ khi chưa có fix hoặc có lỗi AT
        ESP_LOGW(TAG, "No GPS fix or command failed, retrying... (%d/%d)",
                 i + 1, GPS_FIX_RETRY_COUNT);
        vTaskDelay(pdMS_TO_TICKS(GPS_RETRY_DELAY_MS));
      }

      // 3. Tắt GPS (luôn cố gắng tắt dù có fix hay không)
      // Lệnh tắt không quan trọng kết quả, nên không cần check err
      sim4g_at_send_by_id(SIM4G_AT_CMD_GPS_DISABLE_ID, response,
                          sizeof(response), GPS_ENABLE_TIMEOUT_MS);

    cleanup_and_callback:
      // ⚠️ FIX 4: Gọi callback và tiếp tục vòng lặp
      if (request.callback) {
        request.callback(&gps_data);
      }

      // Sau khi hoàn thành hoặc thất bại, quay lại chờ queue
      // (Đã được xử lý bởi vòng lặp while(1) và xQueueReceive)
    }
  }
  // Task không bao giờ nên thoát, nhưng nếu có thì cần cleanup
  // vTaskDelete(NULL);
}
