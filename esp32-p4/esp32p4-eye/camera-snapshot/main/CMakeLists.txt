idf_component_register(SRCS "main.c" "camera.c"
                      INCLUDE_DIRS "."
                      REQUIRES esp32_p4_eye_noglib esp_lcd esp_timer)
