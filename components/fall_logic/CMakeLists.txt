idf_component_register(SRCS "src/fall_logic.c"
                      INCLUDE_DIRS "include"
                      REQUIRES device_state log
                      PRIV_REQUIRES freertos esp_timer mpu6050 debugs event_bus)


