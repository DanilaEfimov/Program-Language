cmake_minimum_required(VERSION 3.20)

project(pl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()

find_package(Boost REQUIRED COMPONENTS json program_options)

add_subdirectory(src/ir)
add_subdirectory(src/vm)
add_subdirectory(src/compiler)

find_package(GTest REQUIRED)
include(CTest)

if(BUILD_TESTING AND EXISTS ${CMAKE_SOURCE_DIR}/tests)
    add_subdirectory(tests)
endif()
