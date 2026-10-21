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
        esp_app_format

        ota_update
        user_mqtt
        json_wrapper
        data_manager
        comm
        mpu6050
        fall_logic
        sim4g_gps
        wifi_connect
        event_handler
        buzzer
        led_indicator
        alert_coordinator

    PRIV_REQUIRES
)
