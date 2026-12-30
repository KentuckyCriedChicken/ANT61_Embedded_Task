cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/communications_handling"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/health_monitor"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/error_handler"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/expression_parser"
    "${CMAKE_CURRENT_LIST_DIR}/../../components/packet_handling")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ant61_target_communications)
idf_component_get_property(comms_lib communications_handling COMPONENT_LIB)
target_compile_options(${comms_lib} PRIVATE -fstack-usage)
