cmake_minimum_required(VERSION 3.24)
project(wave_adaptive_analysis LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(DANDELION_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_executable(wave_analysis
    wave_analysis.cpp
    ${DANDELION_ROOT}/src/trail/ribbon/ribbon_trail.cpp)
target_include_directories(wave_analysis PRIVATE
    ${DANDELION_ROOT}/src
    ${DANDELION_ROOT}/deps)
if(MSVC)
    target_compile_options(wave_analysis PRIVATE /utf-8)
endif()
