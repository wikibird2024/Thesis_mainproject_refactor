# alert_coordinator/CMakeLists.txt
idf_component_register(
    # Khai báo file nguồn trong thư mục con 'src'
    SRCS "src/alert_coordinator.c"
    
    # Khai báo thư mục header
    INCLUDE_DIRS "include"
    
    # REQUIRES: Public dependencies (Chỉ cần device_state để định nghĩa struct)
    REQUIRES 
        device_state    

    # PRIV_REQUIRES: Private dependencies (Các component được gọi trong .c)
    PRIV_REQUIRES 
        heap
        log
        buzzer          
        led_indicator   
        sim4g_gps       
        cloud_mqtt       
        json_payload    # Component Wrapper của bạn
)
