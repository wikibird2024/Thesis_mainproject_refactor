# Code style: naming

Author: Hao Tran

One naming style for the whole firmware. It follows ESP-IDF's own style
(`esp_wifi_connect()`, `gpio_set_level()`), so our calls read the same as the
framework calls next to them. This overrides the general team rule
`Module_Verb()`: in an ESP-IDF project, `module_verb()` is the normal form.

## Names

| Kind | Pattern | Example |
|---|---|---|
| Component, file | `lower_snake` noun that says what it is | `cloud_mqtt/`, `cloud_mqtt.c` |
| Public function | `<component>_<verb>[_<object>]` | `cloud_mqtt_publish_alert()` |
| Bool getter | `<component>_is_*` / `_has_*` | `device_state_is_fall_detected()` |
| Static function | `snake_case`, no prefix | `parse_gps_info_response()` |
| Static variable | `s_` + snake_case | `s_is_initialized`, `s_led_task_handle` |
| Global variable (rare) | `g_<component>_` + snake_case | `g_sim4g_at_mutex` |
| Local, parameter, field | snake_case, says what it holds | `status_json`, `rx_bytes`, `timeout_ms` |
| Type | snake_case + `_t`; public types carry the component prefix or a domain noun used everywhere | `event_bus_event_t`, `gps_location_t` |
| Enum value, public macro | `<COMPONENT>_` + capitals | `EVENT_BUS_FALL_DETECTED`, `DEVICE_STATE_PHONE_MAX_LEN` |
| Kconfig option | `<COMPONENT>_` + capitals; `APP_` for `main` | `CONFIG_WIFI_LINK_SSID`, `CONFIG_APP_MQTT_STATUS_PUBLISH_MS` |
| FreeRTOS task name | snake_case, at most 15 characters (longer names are cut off) | `"alert_dispatch"` |
| Log TAG | component name in capitals | `static const char *TAG = "CLOUD_MQTT";` |
| Header guard | file name in capitals + `_H` | `DEVICE_STATE_H` |

## Words

- Units in the name: `timeout_ms`, `CONFIG_FALL_LOGIC_HIGH_G_THRESHOLD_MG`.
- Bools read as yes/no: `is_sent`, `s_is_active_high`.
- No empty names: `data`, `info`, `tmp`, `res`, `flag` alone.
- Only common short forms: `id`, `len`, `max`, `ms`, `rx`, `tx`, `gpio`, `i2c`.
  Plain loop counters may be `i` / `j`.
- Names from outside (ESP-IDF, datasheets, AT commands) keep their own spelling.

## Renaming a Kconfig option

Add a line `CONFIG_OLD CONFIG_NEW` to `sdkconfig.rename` in that component's
folder, so values already saved in `sdkconfig` carry over.
