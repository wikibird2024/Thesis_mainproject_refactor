idf_component_register(
    SRCS "fall_logic.c"
    INCLUDE_DIRS "."
    REQUIRES data_manager log
    PRIV_REQUIRES freertos esp_timer mpu6050 debugs event_handler
)
