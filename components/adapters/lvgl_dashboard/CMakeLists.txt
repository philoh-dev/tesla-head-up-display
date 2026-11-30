include("${CMAKE_CURRENT_LIST_DIR}/sources.cmake")
idf_component_register(SRCS ${DASHBOARD_SOURCES} INCLUDE_DIRS "include" REQUIRES dashboard esp_timer lvgl)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_20)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
# Inline sampling and RGB565 interpolation in the ESP32-S3's per-pixel loop.
set_property(SOURCE src/vertical_optical_warp.cpp APPEND PROPERTY COMPILE_OPTIONS -O2)
