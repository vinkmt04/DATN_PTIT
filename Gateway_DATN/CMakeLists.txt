# The following lines of boilerplate have to be in your project's CMakeLists
# in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(i2s_recorder_test)

target_link_libraries(${CMAKE_PROJECT_NAME}.elf PRIVATE "-Wl,--whole-archive" __idf_espressif__mdns "-Wl,--no-whole-archive")

idf_component_get_property(lvgl_lib lvgl__lvgl COMPONENT_LIB)
target_include_directories(${lvgl_lib} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/components/ui_display/include")
target_compile_definitions(${lvgl_lib} PRIVATE
    LV_MEM_CUSTOM_ALLOC=lv_psram_malloc
    LV_MEM_CUSTOM_FREE=lv_psram_free
    LV_MEM_CUSTOM_REALLOC=lv_psram_realloc
)
