cmake_minimum_required(VERSION 3.16)

project(RISC-Vsim LANGUAGES CXX)

add_executable(RISC-Vsim
    src/main.cpp
    src/decoder/decoder.cpp
    src/decoder/i_type.cpp
    src/decoder/r_type.cpp
    src/decoder/s_type.cpp
    src/decoder/b_type.cpp
    src/decoder/j_type.cpp
    src/simulator/simulator.cpp
    src/simulator/pipeline.cpp
    src/simulator/trace.cpp
)

target_include_directories(RISC-Vsim PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(RISC-Vsim PRIVATE cxx_std_14)
set_target_properties(RISC-Vsim PROPERTIES CXX_EXTENSIONS OFF)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME submission_checks COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/check.py $<TARGET_FILE:RISC-Vsim>)
endif()
