# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(camera-snapshot)

# BSP 2.0.3 noglib leaves two unused lv_indev_t declarations in its source.
# Provide only the missing type and keep those warnings from being errors.
idf_component_get_property(BSP_COMPONENT_LIB espressif__esp32_p4_eye_noglib COMPONENT_LIB)
target_compile_options(${BSP_COMPONENT_LIB} PRIVATE
                       -include${CMAKE_CURRENT_LIST_DIR}/bsp_noglib_compat.h
                       -Wno-error=unused-variable
                       -Wno-error=unused-const-variable)
