# Contributing to ESP32 Fall Detection System

## Build & Development Setup

### Prerequisites
- **ESP-IDF v5.0+** (installed and toolchain configured)
- **ESP32 DevKit** with connected:
  - MPU6050 (I2C: GPIO 21/SDA, GPIO 22/SCL)
  - EC800K 4G Module (UART2: GPIO 16/RX, GPIO 17/TX)
  - Buzzer (GPIO 25)
  - LED indicator (GPIO 26)

### Quick Start

```bash
# 1. Clone and enter project
git clone <repo> && cd mainproject_refactor

# 2. Configure build
idf.py set-target esp32
idf.py menuconfig   # Configure Wi-Fi, MQTT broker, phone number, APN

# 3. Build and flash
idf.py build
idf.py flash -p /dev/ttyUSB0 -b 921600

# 4. Monitor logs
idf.py monitor -p /dev/ttyUSB0
```

### Build Targets
- `idf.py build` — Compile firmware
- `idf.py clean` — Remove build artifacts
- `idf.py fullclean` — Remove build and cache

## Project Structure

```
mainproject_refactor/
├── .github/workflows/       # CI/CD pipelines (GitHub Actions)
├── docs/                    # Documentation
│   └── API_REFERENCE.txt    # Auto-generated API function list
├── tools/                   # Build and utility scripts
│   └── env.sh               # Environment setup helper
├── components/              # Modular components (see below)
├── main/                    # Application entry point
│   ├── main.c               # ESP-IDF entry point (calls app_main)
│   └── app_main.c           # App logic: task orchestration
├── CMakeLists.txt           # Root build configuration
├── Kconfig.toplevel         # Global configuration menu
└── README.md                # Project overview
```

## Component Architecture

Each component is now **self-contained in a single folder** with a flat structure for simplicity:

### Typical Component Structure
```
component_name/
├── CMakeLists.txt                # Build configuration
├── Kconfig                       # Component-specific options (optional)
├── README.md                     # Component documentation (optional)
├── component_name.h              # PUBLIC API header
├── component_name.c              # Main implementation
├── component_name_internal.h     # Private headers (optional)
└── component_name_internal.c     # Internal implementation (optional)
```

### Example: sim4g_gps
```
sim4g_gps/
├── CMakeLists.txt
├── Kconfig
├── sim4g_gps.h                   # Public API
├── sim4g_gps.c                   # API layer
├── sim4g_gps_logic.h/c           # Business logic (parsing, state)
├── sim4g_network_logic.h/c       # Network logic (SMS, APN)
├── sim4g_at.h/c                  # Driver layer (UART communication)
└── sim4g_at_table.h/c            # AT command strings & lookup tables
```

### File Naming Convention
- **Public headers**: `component_name.h` (the only file others include)
- **Implementation**: `component_name.c` (exports functions from .h)
- **Internal headers**: `component_name_internal.h` or `component_name_logic.h`
- **Utilities**: `component_name_utils.c`, `component_name_driver.c`

### Why Flat Structure?
- Simpler navigation: all component files in one folder
- Easier for small components: no unnecessary subdirectories
- Faster access: no need to check both `src/` and `include/`
- Cleaner git: fewer directory creations/deletions

### Component Dependencies
```
main (app_main.c)
├── fall_logic           (fall detection FSM)
├── mpu6050              (sensor driver)
├── alert_coordinator    (triggers alerts)
│   ├── buzzer
│   ├── led_indicator
│   ├── sim4g_gps        (sends SMS)
│   └── user_mqtt        (publishes JSON)
├── data_manager         (state storage)
├── event_handler        (event bus)
└── wifi_connect         (connectivity)
```

## Adding a New Component

1. **Create directory structure:**
   ```bash
   mkdir -p components/my_feature/{include,src/logic,src/driver}
   ```

2. **Create files:**
   - `CMakeLists.txt` — Register with ESP-IDF
   - `Kconfig` — Configuration options (optional)
   - `include/my_feature.h` — Public API
   - `src/api/my_feature.c` — API implementation
   - `src/logic/my_feature_logic.c/h` — Business logic
   - `src/driver/my_feature_driver.c/h` — Hardware I/O

3. **Example CMakeLists.txt:**
   ```cmake
   idf_component_register(
     SRCS "src/api/my_feature.c" "src/logic/my_feature_logic.c" "src/driver/my_feature_driver.c"
     INCLUDE_DIRS "include"
     PRIV_INCLUDE_DIRS "src"
     REQUIRES "esp_driver_gpio" "esp_driver_uart"
   )
   ```

4. **Register in main:** Add `#include "my_feature.h"` and call `my_feature_init()` in `app_main.c`

## Code Style

- **Naming:** snake_case for functions, UPPER_CASE for macros
- **Error Handling:** Return `esp_err_t`, use `ESP_ERROR_CHECK()` in init
- **Logging:** Use `ESP_LOGI(TAG, ...)` for info, `ESP_LOGW(TAG, ...)` for warnings
- **Memory:** Free all malloc'd memory; prefer stack over heap in critical paths
- **Comments:** Only for "why", not "what" — use self-documenting code

Example:
```c
static const char *TAG = "MY_FEATURE";

esp_err_t my_feature_init(void) {
  ESP_LOGI(TAG, "Initializing...");
  
  esp_err_t ret = gpio_config(&gpio_conf);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "GPIO init failed: %s", esp_err_to_name(ret));
    return ret;
  }
  
  return ESP_OK;
}
```

## Configuration Menu

Run `idf.py menuconfig` to access:
- **WiFi Credentials** → SSID, password
- **MQTT Broker** → Host, port, topics
- **SIM4G Defaults** → Phone number, APN
- **Fall Logic** → Detection sensitivity, check interval
- **Task Priorities** → FreeRTOS task scheduling

## Testing Checklist

- [ ] Build succeeds without warnings
- [ ] Flashing completes, device boots normally
- [ ] All tasks spawn and run (check serial logs)
- [ ] Wi-Fi connects within 10 seconds
- [ ] MQTT connects and publishes heartbeat
- [ ] MPU6050 reads stable sensor data
- [ ] Buzzer and LED respond to test commands
- [ ] Fall detection triggers on simulated fall pattern
- [ ] GPS request receives callback with valid data
- [ ] SMS sends to configured phone number

## Debugging Tips

1. **Enable verbose logging:**
   ```bash
   idf.py monitor -p /dev/ttyUSB0 --print-filter="*:V"
   ```

2. **Check memory usage:**
   ```c
   ESP_LOGI(TAG, "Free heap: %d bytes", esp_get_free_heap_size());
   ```

3. **Monitor tasks:**
   ```c
   vTaskList(pcWriteBuffer);  // Print to serial
   ```

4. **Force crash to see stack trace:**
   ```bash
   idf.py monitor -p /dev/ttyUSB0 -e <regex>  # Exit on pattern
   ```

## Commit Message Format

```
<type>: <short description (50 chars max)>

<optional detailed explanation>

<optional issue reference: closes #123>

Co-Authored-By: Your Name <email>
```

Types: `feat`, `fix`, `refactor`, `docs`, `test`, `chore`, `cleanup`

Example:
```
fix: handle missing GPS data in fallback alert

Previously, alert_coordinator_trigger_fall_alert(NULL) would crash
if GPS data was unavailable. Now it uses cached coordinates or
a default fallback location.

Fixes #45
```
