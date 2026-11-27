idf_component_register(
    SRCS "src/rm690b0_display.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lvgl_dashboard driver esp_timer esp_lcd
)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_20)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
