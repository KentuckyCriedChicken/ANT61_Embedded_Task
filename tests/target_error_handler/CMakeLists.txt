cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/error_handler"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/expression_parser"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/packet_handling"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(error_handler_target_verification)

idf_component_get_property(
    error_lib error_handler COMPONENT_LIB
)

target_compile_options(
    ${error_lib} PRIVATE -fstack-usage
)