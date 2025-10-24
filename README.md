mainproject/
├── CMakeLists.txt               # Tệp build gốc
├── sdkconfig / sdkconfig.old    # Cấu hình toàn dự án
├── readme.txt                   # Tài liệu dự án chính
├── dependencies.lock            # Khóa phụ thuộc (ESP-IDF v5+)
│
├── main/                        # Entry-point của firmware
│   ├── main.c                   # Khởi tạo hệ thống, các task chính
│   ├── CMakeLists.txt
│   └── idf_component.yml        # Khai báo phụ thuộc ngoài (nếu có)
│
├── components/                  # Các module riêng biệt
│   ├── buzzer/                  # Cảnh báo bằng âm thanh
│   ├── comm/                    # Giao tiếp UART (dành cho SIM)
│   ├── debugs/                  # In log, kiểm tra hệ thống
│   ├── fall_logic/              # Xử lý logic phát hiện té ngã
│   ├── led_indicator/           # Điều khiển LED báo trạng thái
│   ├── mpu6050/                 # Đọc cảm biến gia tốc
│   ├── mqtt_client/             # Gửi JSON đến MQTT Broker
│   ├── sim4g_gps/               # SIM EC800K: GPS + SMS
│   ├── wifi_connect/            # Kết nối Wi-Fi
│   └── bash.sh                  # Script hỗ trợ (nên đưa ra ngoài /tools)

ESP32 Fall Detection System
---------------------------

Modular ESP-IDF project to detect falls using MPU6050, alert via buzzer, send GPS via 4G SIM (EC800K), and publish MQTT in JSON format.

Components:
- wifi_connect: WiFi manager
- mqtt_client: JSON publisher
- sim4g_gps: 4G GPS + SMS module
- mpu6050: Motion sensor
- buzzer, led_indicator: Alert system
- fall_logic: Core detection
- comm, debugs: UART + Logging

Main Flow:
1. Connect WiFi
2. Connect MQTT broker
3. Monitor MPU6050
4. On fall: buzz, send SMS with GPS, and publish MQTT JSON

Tested with ESP-IDF v5.x

Author: wikibird | July 2025

sim4g_gps/
├── CMakeLists.txt        # Đăng ký component với ESP-IDF
├── Kconfig               # Các option cấu hình nếu cần
├── include/              # Public API headers
│   └── sim4g_gps.h       # API cho component: init, request_location, send_sms
└── src/                  # Implementation
    ├── api/
    │   └── sim4g_gps.c   # Triển khai public API, gọi logic/driver bên trong
    ├── driver/
    │   ├── sim4g_at.c    # Driver trực tiếp giao tiếp với module 4G (UART)
    │   ├── sim4g_at.h
    │   └── sim4g_at_table.h # Kiểu struct và enum cho bảng AT
    └── logic/
        ├── sim4g_gps_logic.c   # Logic xử lý GPS, callback, parse dữ liệu
        ├── sim4g_gps_logic.h
        ├── sim4g_network_logic.c # Logic gửi SMS, quản lý queue, timeout
        └── sim4g_network_logic.h

          ┌───────────────┐
          │   API Layer   │ <- app/main gọi
          │ sim4g_gps.h   │
          └───────┬───────┘
                  │
          ┌───────▼───────┐
          │  Logic Layer  │ <- xử lý SMS, APN, GPS
          │ sim4g_gps_logic│
          └───────┬───────┘
                  │
          ┌───────▼───────┐
          │  Driver Layer │ <- chỉ gửi lệnh AT
          │ sim4g_at.c/h │
          └───────┬───────┘
                  │
          ┌───────▼───────┐
          │  AT Table     │ <- chứa chuỗi lệnh
          │ sim4g_at_table│
          └───────────────┘
