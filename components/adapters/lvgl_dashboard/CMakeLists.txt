include("${CMAKE_CURRENT_LIST_DIR}/sources.cmake")
idf_component_register(SRCS ${DASHBOARD_SOURCES} INCLUDE_DIRS "include" REQUIRES dashboard esp_timer lvgl)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_20)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
