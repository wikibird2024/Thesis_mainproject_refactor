idf_component_register(
    SRCS 
        "main.c"
        "app_main.c"
    
    INCLUDE_DIRS 
        "."
    
    # Public dependencies - COMPONENTS CHÍNH MÀ MÃ NGUỒN CỦA BẠN SỬ DỤNG
    REQUIRES 
        freertos             
        esp_common          
        log              
        nvs_flash            
        user_mqtt            
        json_wrapper         
        data_manager         
        comm
        # Đã chuyển từ PRIV_REQUIRES:
        mpu6050             # Cần để gọi mpu6050_get_sensor_data()
        fall_logic          # Cần để gọi fall_logic_detect_fall()
        sim4g_gps           # Cần để gọi sim4g_gps_request_location()
        wifi_connect        # Cần nếu bạn gọi hàm kết nối Wi-Fi tại đây
        event_handler       # Cần nếu bạn gọi hàm xử lý sự kiện
        buzzer              # Cần để gọi buzzer_activate()
        led_indicator       # Cần để gọi led_indicator_set_mode()
        alert_coordinator

    # Private dependencies - Có thể để trống hoặc chỉ giữ lại các dependency core
    PRIV_REQUIRES 
        # (Để trống hoặc giữ lại các dependencies khác không thuộc core)
)
