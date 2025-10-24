idf_component_register(SRCS "src/user_mqtt.c"
                    INCLUDE_DIRS "include"
                    EMBED_FILES "adafruitio_root_ca.pem"
                    REQUIRES "mqtt" "data_manager" "json_wrapper" "log")
