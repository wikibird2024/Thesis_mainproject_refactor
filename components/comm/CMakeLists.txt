idf_component_register(
    SRCS "comm_gpio.c" "comm_i2c.c" "comm_pwm.c" "comm_uart.c"
    INCLUDE_DIRS "."
    REQUIRES driver log freertos
)
