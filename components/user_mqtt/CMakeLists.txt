idf_component_register(
    SRCS "user_mqtt.c"
    INCLUDE_DIRS "."
    REQUIRES mqtt data_manager json_wrapper log
    EMBED_FILES "adafruitio_root_ca.pem"
)
