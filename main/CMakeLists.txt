idf_component_register(
    SRCS
        "main.c"
        "app_main.c"

    INCLUDE_DIRS
        "."

    REQUIRES
        freertos
        esp_common
        esp_timer
        nvs_flash

        cloud_mqtt
        json_payload
        device_state
        comm
        mpu6050
        fall_logic
        sim4g_gps
        wifi_link
        event_bus
        buzzer
        led_indicator
        alert_coordinator

    PRIV_REQUIRES
)
