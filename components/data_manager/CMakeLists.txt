idf_component_register(
    SRCS "data_manager.c"
    INCLUDE_DIRS "."
    REQUIRES freertos log sim4g_gps
    PRIV_REQUIRES esp_timer event_handler
)
