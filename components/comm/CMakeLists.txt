idf_component_register(
    SRCS "src/comm_i2c.c"
         "src/comm_uart.c"
         "src/comm_gpio.c"
         "src/comm_pwm.c"
    INCLUDE_DIRS "include"
    REQUIRES driver log freertos
)
