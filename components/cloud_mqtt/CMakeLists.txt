idf_component_register(SRCS "src/cloud_mqtt.c"
                    INCLUDE_DIRS "include"
                    EMBED_FILES "adafruitio_root_ca.pem"
                    REQUIRES "mqtt" "device_state" "json_payload" "log")
