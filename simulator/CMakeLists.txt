find_package(SDL2 CONFIG QUIET)
if(TARGET SDL2::SDL2)
    set(TESLA_HEADUP_SDL_TARGET SDL2::SDL2)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    set(TESLA_HEADUP_SDL_TARGET PkgConfig::SDL2)
endif()
if(WIN32)
    add_compile_definitions(SDL_MAIN_HANDLED)
endif()

include(FetchContent)
set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
set(
    LV_BUILD_CONF_PATH
    "${CMAKE_CURRENT_SOURCE_DIR}/lv_conf.h"
    CACHE FILEPATH "" FORCE
)
FetchContent_Declare(
    lvgl
    URL https://github.com/lvgl/lvgl/archive/c033a98afddd65aaafeebea625382a94020fe4a7.tar.gz
    URL_HASH SHA256=9c6f8230d0b0e11141aad8f047af699322dbd3d37b2c41170b1526c12d5dfbb3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(lvgl)


set(DASHBOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../components/adapters/lvgl_dashboard")
include("${DASHBOARD_DIR}/sources.cmake")
list(TRANSFORM DASHBOARD_SOURCES PREPEND "${DASHBOARD_DIR}/")
add_library(tesla_headup_lvgl_dashboard_canvas ${DASHBOARD_SOURCES})
target_include_directories(tesla_headup_lvgl_dashboard_canvas PUBLIC "${DASHBOARD_DIR}/include")
target_link_libraries(tesla_headup_lvgl_dashboard_canvas PUBLIC tesla_headup_dashboard lvgl::lvgl)
target_compile_features(tesla_headup_lvgl_dashboard_canvas PUBLIC cxx_std_20)
if(TESLA_HEADUP_DASHBOARD_LAYOUT STREQUAL "perspective")
    target_compile_definitions(tesla_headup_lvgl_dashboard_canvas PUBLIC TESLA_HEADUP_DASHBOARD_LAYOUT_PERSPECTIVE=1)
endif()
add_executable(tesla_headup_simulator lvgl_sdl_display.cpp main.cpp)
target_link_libraries(tesla_headup_simulator PRIVATE tesla_headup_hud_runtime tesla_headup_lvgl_dashboard_canvas ${TESLA_HEADUP_SDL_TARGET})
target_compile_features(tesla_headup_simulator PRIVATE cxx_std_20)
set(simulator_targets tesla_headup_lvgl_dashboard_canvas tesla_headup_simulator)
if(TESLA_HEADUP_BUILD_TESTS)
    add_executable(tesla_headup_lvgl_dashboard_canvas_tests ../tests/test_main.cpp
        ../tests/integration/lvgl_minimalistic_dashboard_canvas_test.cpp
        ../tests/integration/prepared_image_storage_test.cpp)
    target_sources(tesla_headup_lvgl_dashboard_canvas_tests PRIVATE ../tests/integration/vertical_optical_warp_test.cpp)
    target_include_directories(tesla_headup_lvgl_dashboard_canvas_tests PRIVATE ../tests/support)
    target_link_libraries(tesla_headup_lvgl_dashboard_canvas_tests PRIVATE tesla_headup_lvgl_dashboard_canvas tesla_headup_hud_runtime tesla_headup_dashkit_tesla)
    target_compile_features(tesla_headup_lvgl_dashboard_canvas_tests PRIVATE cxx_std_20)
    add_test(NAME tesla_headup_lvgl_dashboard_canvas_tests COMMAND tesla_headup_lvgl_dashboard_canvas_tests)
    add_executable(tesla_headup_sdl_display_tests lvgl_sdl_display.cpp ../tests/test_main.cpp ../tests/integration/sdl_display_test.cpp)
    target_include_directories(tesla_headup_sdl_display_tests PRIVATE . ../tests/support)
    target_link_libraries(tesla_headup_sdl_display_tests PRIVATE tesla_headup_lvgl_dashboard_canvas tesla_headup_dashkit_tesla ${TESLA_HEADUP_SDL_TARGET})
    target_compile_features(tesla_headup_sdl_display_tests PRIVATE cxx_std_20)
    add_test(NAME tesla_headup_sdl_display_tests COMMAND tesla_headup_sdl_display_tests)
    set_tests_properties(tesla_headup_sdl_display_tests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 60)
    foreach(layout minimalistic perspective)
        string(REPLACE "_" "-" preview_layout "${layout}")
        add_test(NAME tesla_headup_${layout}_smoke COMMAND tesla_headup_simulator --preview-${preview_layout} --direct-view --smoke-test)
        set_tests_properties(tesla_headup_${layout}_smoke PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    endforeach()
    list(APPEND simulator_targets tesla_headup_lvgl_dashboard_canvas_tests tesla_headup_sdl_display_tests)
endif()
foreach(target IN LISTS simulator_targets)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
endforeach()
if(WIN32 AND TARGET SDL2::SDL2)
    foreach(target tesla_headup_simulator tesla_headup_sdl_display_tests)
        if(TARGET ${target})
            add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SDL2::SDL2>" "$<TARGET_FILE_DIR:${target}>")
        endif()
    endforeach()
endif()
