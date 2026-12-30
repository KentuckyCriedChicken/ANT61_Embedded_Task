cmake_minimum_required(VERSION 3.22)
project(packet_tests LANGUAGES C)
enable_testing()
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

set(packet_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../components/packet_handling")
add_executable(test_crc16 test_crc16.c "${packet_dir}/crc16.c")
target_include_directories(test_crc16 PRIVATE "${packet_dir}")
target_compile_features(test_crc16 PRIVATE c_std_11)
if(MSVC)
    target_compile_options(test_crc16 PRIVATE /W4)
else()
    target_compile_options(test_crc16 PRIVATE -Wall -Wextra -Wconversion -Wpedantic)
endif()

add_test(NAME crc16_contract COMMAND test_crc16)
add_test(NAME crc16_reference COMMAND Python3::Interpreter
    "${CMAKE_CURRENT_SOURCE_DIR}/test_crc16_reference.py" $<TARGET_FILE:test_crc16>)

add_executable(test_cobs test_cobs.c "${packet_dir}/cobs.c")
target_include_directories(test_cobs PRIVATE "${packet_dir}")
target_compile_features(test_cobs PRIVATE c_std_11)
if(MSVC)
    target_compile_options(test_cobs PRIVATE /W4 /WX)
else()
    target_compile_options(test_cobs PRIVATE -Wall -Wextra -Wconversion -Wpedantic -Werror)
endif()

add_test(NAME cobs_contract COMMAND test_cobs)
add_test(NAME cobs_reference COMMAND Python3::Interpreter
    "${CMAKE_CURRENT_SOURCE_DIR}/test_cobs_reference.py" $<TARGET_FILE:test_cobs>)

foreach(operation IN ITEMS encode decode integration)
    set(target test_packet_${operation})
    add_executable(${target} "${target}.c"
        "${packet_dir}/packet_handling.c" "${packet_dir}/crc16.c" "${packet_dir}/cobs.c")
    target_include_directories(${target} PRIVATE "${packet_dir}/include")
    target_compile_features(${target} PRIVATE c_std_11)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wconversion -Wpedantic -Werror)
    endif()
    add_test(NAME packet_${operation}_contract COMMAND ${target})
    add_test(NAME packet_${operation}_reference COMMAND Python3::Interpreter -B
        "${CMAKE_CURRENT_SOURCE_DIR}/${target}_reference.py" $<TARGET_FILE:${target}>)
endforeach()

add_test(NAME packet_endurance COMMAND Python3::Interpreter -B
    "${CMAKE_CURRENT_SOURCE_DIR}/test_packet_endurance.py" $<TARGET_FILE:test_packet_integration>)
if(WIN32)
    add_executable(benchmark_packet_handling benchmark_packet_handling.c
        "${packet_dir}/packet_handling.c" "${packet_dir}/crc16.c" "${packet_dir}/cobs.c")
    target_include_directories(benchmark_packet_handling PRIVATE "${packet_dir}" "${packet_dir}/include")
    target_compile_features(benchmark_packet_handling PRIVATE c_std_11)
endif()
