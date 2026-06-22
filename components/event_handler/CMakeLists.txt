idf_component_register(
    SRCS "event_handler.c"
    INCLUDE_DIRS "."
    REQUIRES fall_logic buzzer led_indicator sim4g_gps
)
