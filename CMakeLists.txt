cmake_minimum_required(VERSION 3.10)
project(stock_tracker)

# Use C++17 standard
set(CMAKE_CXX_STANDARD 17)

# Include header files (move to include/ in future)
include_directories(include)
include_directories(src)  # Include .hpp if still in src/

# Grab all .cpp files from src/
file(GLOB SOURCES "src/*.cpp")

# Create the executable
add_executable(stock-tracker ${SOURCES})

# Find required packages
find_package(CURL REQUIRED)
find_package(nlohmann_json 3.2.0 REQUIRED)

# Link libraries
target_link_libraries(stock-tracker PRIVATE CURL::libcurl nlohmann_json::nlohmann_json)

# Support filesystem if using GCC < 10
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    execute_process(
        COMMAND ${CMAKE_CXX_COMPILER} -dumpversion
        OUTPUT_VARIABLE GCC_VERSION
    )
    if(GCC_VERSION VERSION_LESS 10)
        target_link_libraries(stock-tracker PRIVATE stdc++fs)
    endif()
endif()

# 🔊 Sound Note:
# `aplay` must be available on system, and `sound/alert.wav` must exist.
# No additional link is required since sound is triggered with system("aplay ...")

