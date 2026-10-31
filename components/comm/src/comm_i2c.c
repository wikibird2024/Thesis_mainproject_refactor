#include "comm_i2c.h"
#include "driver/i2c.h"
#include "esp_log.h"

static const char *TAG = "COMM_I2C";
static bool s_is_i2c_initialized[I2C_NUM_MAX] = {false, false};

// ──────────────────────────────────────────────────────────────────────────
// Initialization and De-initialization
// ──────────────────────────────────────────────────────────────────────────

esp_err_t comm_i2c_init(i2c_port_t i2c_port_num, int sda_pin, int scl_pin,
                        uint32_t clk_speed) {
  if (i2c_port_num >= I2C_NUM_MAX) {
    ESP_LOGE(TAG, "Invalid I2C port number.");
    return ESP_ERR_INVALID_ARG;
  }

  if (s_is_i2c_initialized[i2c_port_num]) {
    ESP_LOGW(TAG, "I2C on port %d is already initialized.", i2c_port_num);
    return ESP_OK;
  }

  i2c_config_t conf = {
      .mode = I2C_MODE_MASTER,
      .sda_io_num = sda_pin,
      .scl_io_num = scl_pin,
      .sda_pullup_en = GPIO_PULLUP_ENABLE,
      .scl_pullup_en = GPIO_PULLUP_ENABLE,
      .master.clk_speed = clk_speed,
  };
  esp_err_t ret = i2c_param_config(i2c_port_num, &conf);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "I2C param config failed (%s)", esp_err_to_name(ret));
    return ret;
  }

  ret = i2c_driver_install(i2c_port_num, conf.mode, 0, 0, 0);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "I2C driver install failed (%s)", esp_err_to_name(ret));
    return ret;
  }

  s_is_i2c_initialized[i2c_port_num] = true;
  ESP_LOGI(TAG, "I2C on port %d initialized successfully.", i2c_port_num);
  return ESP_OK;
}

void comm_i2c_deinit(i2c_port_t i2c_port_num) {
  if (i2c_port_num >= I2C_NUM_MAX || !s_is_i2c_initialized[i2c_port_num]) {
    return;
  }
  i2c_driver_delete(i2c_port_num);
  s_is_i2c_initialized[i2c_port_num] = false;
  ESP_LOGI(TAG, "I2C on port %d de-initialized.", i2c_port_num);
}

// ──────────────────────────────────────────────────────────────────────────
// I2C Write Functions
// ──────────────────────────────────────────────────────────────────────────

esp_err_t comm_i2c_write_byte(i2c_port_t i2c_port_num, uint8_t device_addr,
                              uint8_t reg_addr, uint8_t byte) {
  if (i2c_port_num >= I2C_NUM_MAX || !s_is_i2c_initialized[i2c_port_num]) {
    return ESP_ERR_INVALID_STATE;
  }

  i2c_cmd_handle_t cmd = i2c_cmd_link_create();
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
  i2c_master_write_byte(cmd, reg_addr, true);
  i2c_master_write_byte(cmd, byte, true);
  i2c_master_stop(cmd);
  esp_err_t ret =
      i2c_master_cmd_begin(i2c_port_num, cmd, 1000 / portTICK_PERIOD_MS);
  i2c_cmd_link_delete(cmd);
  return ret;
}

// ──────────────────────────────────────────────────────────────────────────
// I2C Read Functions
// ──────────────────────────────────────────────────────────────────────────

esp_err_t comm_i2c_read(i2c_port_t i2c_port_num, uint8_t device_addr,
                        uint8_t reg_addr, uint8_t *buffer, size_t len) {
  if (i2c_port_num >= I2C_NUM_MAX || !s_is_i2c_initialized[i2c_port_num]) {
    return ESP_ERR_INVALID_STATE;
  }

  i2c_cmd_handle_t cmd = i2c_cmd_link_create();
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
  i2c_master_write_byte(cmd, reg_addr, true);
  i2c_master_start(cmd);
  i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);
  if (len > 1) {
    i2c_master_read(cmd, buffer, len - 1, I2C_MASTER_ACK);
  }
  i2c_master_read_byte(cmd, buffer + len - 1, I2C_MASTER_NACK);
  i2c_master_stop(cmd);
  esp_err_t ret =
      i2c_master_cmd_begin(i2c_port_num, cmd, 1000 / portTICK_PERIOD_MS);
  i2c_cmd_link_delete(cmd);
  return ret;
}

// ──────────────────────────────────────────────────────────────────────────
// Deprecated/Helper Functions (removed from public API)
// ──────────────────────────────────────────────────────────────────────────
// esp_err_t comm_i2c_write(uint8_t device_addr, uint8_t reg_addr, uint8_t byte)
// {
//     return comm_i2c_write_byte(CONFIG_COMM_I2C_PORT_NUM, device_addr,
//     reg_addr, data);
// }
//
// esp_err_t comm_i2c_read_byte(uint8_t device_addr, uint8_t reg_addr, uint8_t
// *data) {
//     return comm_i2c_read(CONFIG_COMM_I2C_PORT_NUM, device_addr, reg_addr,
//     data, 1);
// }
