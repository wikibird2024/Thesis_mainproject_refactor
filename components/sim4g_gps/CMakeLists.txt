
idf_component_register(
    SRCS
        "src/api/sim4g_gps.c"
        "src/driver/sim4g_at.c"
        "src/driver/sim4g_at_table.c"
        "src/logic/sim4g_gps_logic.c"
        "src/logic/sim4g_network_logic.c"
    INCLUDE_DIRS
        "include"
    PRIV_INCLUDE_DIRS
        "src"
        "src/api"
        "src/driver"
        "src/logic"
    REQUIRES
        driver log device_state
    PRIV_REQUIRES
        freertos esp_timer comm cloud_mqtt
)
