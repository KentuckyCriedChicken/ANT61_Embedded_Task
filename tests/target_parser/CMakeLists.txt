cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/expression_parser"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(parser_target_verification)
# Enable compiler-generated parser stack usage reports.
idf_component_get_property(parser_lib expression_parser COMPONENT_LIB)

target_compile_options(${parser_lib} PRIVATE
    -fstack-usage
)