idf_component_register(
    SRCS "buzzer.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES debugs comm log freertos driver
)
