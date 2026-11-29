idf_component_register(SRCS "main.cpp"
    REQUIRES dashboard dashkit_ble dashkit_tesla diagnostics esp_diagnostics
        esp_nimble esp_nvs_settings esp_timer hud_runtime lvgl_dashboard
        lvgl_rm690b0 nvs_flash settings telemetry)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)
if(TESLA_HEADUP_OPTICAL_CORRECTION)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TESLA_HEADUP_OPTICAL_CORRECTION=1)
endif()
if(TESLA_HEADUP_FIRMWARE_MODE STREQUAL "demo")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TESLA_HEADUP_DASHPILOT_DEMO=1)
endif()
if(TESLA_HEADUP_FIRMWARE_MODE STREQUAL "optical_calibration")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE TESLA_HEADUP_OPTICAL_CALIBRATION=1)
endif()
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wpedantic -Werror)
