idf_component_register(
    SRCS "alert_coordinator.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES buzzer led_indicator sim4g_gps user_mqtt json_wrapper log data_manager
)
