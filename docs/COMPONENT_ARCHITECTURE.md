# Component Architecture & Design Patterns

## Overview

The ESP32 Fall Detection System uses a **modular, layered architecture** to separate concerns and enable independent testing/maintenance of each component.

```
┌─────────────────────────────────────────────────┐
│           Application Layer (main/)             │
│  - Task orchestration                           │
│  - Event coordination                           │
└─────────────────────────────────────────────────┘
         ↓
┌─────────────────────────────────────────────────┐
│        Component Public APIs (include/)         │
│  - Clean, versioned interfaces                  │
│  - Callbacks, error handling                    │
└─────────────────────────────────────────────────┘
         ↓
┌─────────────────────────────────────────────────┐
│     Logic Layer (src/logic/)                    │
│  - State machines, algorithms                   │
│  - Business logic independent of hardware       │
└─────────────────────────────────────────────────┘
         ↓
┌─────────────────────────────────────────────────┐
│      Driver Layer (src/driver/)                 │
│  - Hardware I/O (UART, I2C, GPIO, SPI)         │
│  - Interrupt handlers, timers                   │
└─────────────────────────────────────────────────┘
         ↓
┌─────────────────────────────────────────────────┐
│        ESP-IDF Hardware Abstraction             │
│  - esp_driver_gpio, esp_driver_uart, etc.      │
└─────────────────────────────────────────────────┘
```

---

## Core Components

### 1. **fall_logic** — Fall Detection FSM
**Purpose:** Detect falls using accelerometer data  
**Pattern:** State Machine (3 states)  
**Input:** Raw sensor data from MPU6050  
**Output:** Fall confirmation event  

```
NORMAL
  ↓
  [acceleration spike?] → FALLING
              ↓
      [sustained fall pattern?] → CONFIRMED
              ↓
           [alert triggered]
```

**Public API:**
```c
esp_err_t fall_logic_init(void);
fall_logic_state_t fall_logic_check(sensor_data_t *data, fall_logic_state_t current);
```

---

### 2. **mpu6050** — Motion Sensor Driver
**Purpose:** Read 3-axis accelerometer data  
**Pattern:** Hardware Driver  
**Interface:** I2C (ESP32 pins 21/22)  

**Layers:**
- **API** (`include/mpu6050.h`): `mpu6050_init()`, `mpu6050_read_data()`
- **Logic** (`src/logic/`): Data conversion, calibration
- **Driver** (`src/driver/`): I2C register writes/reads

**Data Structure:**
```c
typedef struct {
  float accel_x, accel_y, accel_z;  // m/s²
  float gyro_x, gyro_y, gyro_z;     // deg/s
  float temperature;                 // °C
  uint64_t timestamp_us;
} sensor_data_t;
```

---

### 3. **sim4g_gps** — 4G + GPS Module (EC800K)
**Purpose:** Get GPS location and send SMS alerts  
**Pattern:** Async callback-based driver  
**Interface:** UART2 (ESP32 pins 16/17)  

**Files in component root:**
```
sim4g_gps.h/c              → Public API
sim4g_gps_logic.h/c        → Business logic (GPS parsing, state)
sim4g_network_logic.h/c    → Network logic (SMS, APN configuration)
sim4g_at.h/c               → Driver layer (UART communication)
sim4g_at_table.h/c         → AT command strings & lookup tables
```

**Key Functions:**
```c
esp_err_t sim4g_gps_request_location(sim4g_gps_data_callback_t callback);
  // Async: callback fires when GPS ready
  
typedef void (*sim4g_gps_data_callback_t)(const gps_data_t *data);
```

**Call Stack:**
```
sim4g_gps.c (public API)
  → sim4g_gps_logic.c (process GPS data, manage state)
    → sim4g_at.c (send AT commands via UART)
      → sim4g_at_table.c (lookup command strings)
```

**Why async?** GPS takes 5-30s; blocking would freeze the app.

---

### 4. **alert_coordinator** — Alert Orchestrator
**Purpose:** Coordinate multi-channel alerts (buzzer, SMS, MQTT)  
**Pattern:** Facade (simplifies alert logic)  

**Triggers:**
```c
esp_err_t alert_coordinator_trigger_fall_alert(const gps_data_t *gps_data);
  // Called when fall confirmed
  // Internally calls: buzzer_activate(), sim4g_send_sms(), mqtt_publish_alert()
```

**Why separate?** Decouples fall detection from alert delivery; alerts can be triggered by multiple sources (fall, manual button, health check).

---

### 5. **user_mqtt** — MQTT Client Wrapper
**Purpose:** Publish system status and alerts to MQTT broker  
**Pattern:** Singleton wrapper around esp_mqtt_client  

**Topics:**
```c
"device/{device_id}/status"   ← Heartbeat (every 30s)
"device/{device_id}/alert"    ← Fall alert
```

**Payload Format (JSON):**
```json
{
  "device_id": "ESP32_ABC123",
  "timestamp": 1234567890,
  "event_type": "fall_alert",
  "location": {"lat": 10.7769, "lon": 106.6966},
  "wifi_rssi": -45,
  "uptime_s": 3600
}
```

---

### 6. **wifi_connect** — WiFi Manager
**Purpose:** Connect to WiFi, handle reconnection  
**Pattern:** Event-based state manager  

**Features:**
- Auto-reconnect on disconnect
- IP retrieval for logging
- Signal strength monitoring (RSSI)

**API:**
```c
esp_err_t wifi_connect_sta(TickType_t timeout_ticks);
bool wifi_is_connected(void);
int wifi_get_rssi(void);
```

---

### 7. **data_manager** — State Storage
**Purpose:** Centralized device state (NVS + RAM cache)  
**Pattern:** Singleton with getters/setters  

**Manages:**
- Device ID, phone number
- WiFi/MQTT connection status
- Current GPS location (cached)
- Fall detection status

**Why separate?** Multiple components read/write state; centralized manager prevents race conditions.

---

### 8. **event_handler** — Event Bus
**Purpose:** Decouple event sources from subscribers  
**Pattern:** Observer pattern (publish-subscribe)  

**Events:**
```c
typedef enum {
  SYSTEM_EVENT_WIFI_CONNECTED,
  SYSTEM_EVENT_FALL_DETECTED,
  SYSTEM_EVENT_GPS_READY,
  SYSTEM_EVENT_ALERT_SENT,
} system_event_t;
```

**Usage:**
```c
event_handler_send_event(SYSTEM_EVENT_FALL_DETECTED);
  // Listeners can subscribe and react independently
```

---

### 9. **Peripheral Components** — Actuators
**Pattern:** Simple hardware drivers  

#### **buzzer** — Audio Alert
```c
esp_err_t buzzer_init(void);
esp_err_t buzzer_beep(uint32_t duration_ms);
esp_err_t buzzer_activate(void);  // Continuous
esp_err_t buzzer_stop(void);
```

#### **led_indicator** — Visual Status
```c
esp_err_t led_indicator_init(void);
esp_err_t led_indicator_set_mode(led_mode_t mode);
  // Modes: LED_MODE_NORMAL, LED_MODE_BLINK_ALERT, etc.
```

#### **comm** — Shared Communication Interfaces
Utilities for GPIO, PWM, UART, I2C initialization:
```c
esp_err_t comm_uart_init(int uart_num, int tx_pin, int rx_pin, int baud_rate);
esp_err_t comm_i2c_init(i2c_port_t port, int sda_pin, int scl_pin);
esp_err_t comm_pwm_init(int pin, int freq, ledc_channel_t *channel_out);
```

---

### 10. **json_wrapper** — JSON Payload Builder
**Purpose:** Generate MQTT payloads  
**Pattern:** Builder/Formatter  

**API:**
```c
char *json_wrapper_create_status_payload(void);   // Malloc'd JSON
char *json_wrapper_create_alert_payload(void);    // Malloc'd JSON
  // Caller must free()
```

---

### 11. **debugs** — Logging & Diagnostics
**Purpose:** Debug output, periodic system stats  
**Features:**
- Periodic heap/task monitoring
- Component initialization logs
- Error traces

---

## Data Flow Diagrams

### Normal Operation (Heartbeat)
```
Timer (30s)
  ↓
mqtt_status_publisher_task
  ↓
json_wrapper_create_status_payload()
  ↓
data_manager_get_*() ← reads current state
  ↓
user_mqtt_publish_status()
  ↓
MQTT broker
```

### Fall Detection & Alert
```
fall_detection_coordinator_task (reads sensor every 50ms)
  ↓
mpu6050_read_data()
  ↓
fall_logic_check() ← FSM processes accel data
  ↓
[Fall confirmed?]
  ↓ YES
fall_alert_queue ← event posted
  ↓
alert_dispatcher_task (HIGH PRIORITY)
  ↓
alert_coordinator_trigger_fall_alert()
  ├─→ buzzer_activate() [immediate]
  ├─→ led_indicator_set_mode(LED_MODE_BLINK_ALERT) [immediate]
  ├─→ sim4g_gps_request_location(callback) [async GPS]
  │    ↓
  │    [GPS ready after 5-30s]
  │    ↓
  │    callback → alert_coordinator_trigger_fall_alert(gps_data)
  │    ↓
  │    sim4g_send_sms(phone_number, location)
  │    user_mqtt_publish_alert(json_payload)
  └─→ user_mqtt_publish_alert() [fallback, no fresh GPS]
```

---

## Design Principles

### 1. **Separation of Concerns**
- Each component has a single responsibility
- Driver code isolated from business logic
- No component depends on application tasks

### 2. **Layered Architecture**
- **Public API** is minimal and versioned
- **Logic** layer is testable without hardware
- **Driver** layer can be swapped (e.g., SPI instead of I2C)

### 3. **Async & Non-Blocking**
- Long operations (GPS, MQTT) use callbacks
- No busy-waiting; tasks use queues and delays
- Critical alerts have high-priority task

### 4. **Error Handling**
- All functions return `esp_err_t`
- Errors logged and propagated to caller
- Critical init errors fail fast (`ESP_ERROR_CHECK`)

### 5. **Resource Management**
- All malloc'd memory has matching free()
- Queues and mutexes created once at init
- Task stack sizes tuned per workload (~4KB typical)

---

## Adding Features

### New Alert Channel (e.g., Email via WiFi)
1. Create `components/email_notify/`
2. Implement: init, send_email
3. Add call to `alert_coordinator.c`:
   ```c
   email_notify_send(subject, message);
   ```
4. Register in app_main.c init

### New Sensor (e.g., Temperature)
1. Create `components/temp_sensor/`
2. Follow mpu6050 pattern: API → Logic → Driver
3. Add read task to app_main.c
4. Publish to MQTT via json_wrapper

### New Configuration Option
1. Add to `Kconfig.toplevel`
2. Reference as `CONFIG_MY_OPTION` in code
3. Document in CONTRIBUTING.md

---

## Testing Strategy

### Unit Tests (Per-Component)
- Mock sensor data → verify fall_logic FSM transitions
- Mock MQTT client → verify json_wrapper output
- Mock GPIO/UART → verify driver communication

### Integration Tests (Multiple Components)
- Simulate full fall sequence end-to-end
- Verify SMS and MQTT publish simultaneously
- Check error recovery (e.g., GPS timeout, WiFi reconnect)

### Hardware Tests (On Device)
- Shake device → confirm fall detection works
- Check MQTT broker receives messages
- Verify SMS arrives at phone number
- Monitor memory growth over 24 hours

---

## Performance Targets

| Metric | Target | Notes |
|--------|--------|-------|
| Fall detection latency | <500ms | From impact to alert |
| GPS acquisition | <30s | From request to callback |
| MQTT publish | <2s | From fall event to broker |
| Task scheduling | <10ms | No task starved for >10ms |
| Memory overhead | <2MB | Leave heap for dynamic allocs |
| Power (idle) | <100mW | WiFi on, monitoring MPU6050 |

---

## Troubleshooting

| Symptom | Cause | Fix |
|---------|-------|-----|
| Tasks not spawning | init_components() failed | Check serial log for ESP_ERROR_CHECK failure |
| No GPS data | EC800K not responding | Check UART pins, baud rate, AT command timeouts |
| MQTT disconnects | WiFi weak or broker unreachable | Check RSSI, firewall rules, broker credentials |
| False fall alerts | Sensitivity too high | Lower accel threshold in Kconfig |
| Buzzer not beeping | GPIO misconfigured | Check pin number, PWM channel allocation |

