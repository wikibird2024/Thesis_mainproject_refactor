idf_component_register(
    SRCS "sim4g_at.c" "sim4g_at_table.c" "sim4g_gps.c" "sim4g_gps_logic.c" "sim4g_network_logic.c"
    INCLUDE_DIRS "."
    REQUIRES driver log data_manager
    PRIV_REQUIRES freertos esp_timer comm user_mqtt
)
