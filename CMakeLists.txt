cmake_minimum_required(VERSION 3.10)
project(FincoreBankingSystem)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O2")

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Source files
set(SOURCES
    src/main.cpp
    src/account.cpp
    src/transaction.cpp
    src/frauddetection.cpp
    src/server.cpp
)

# Create executable
add_executable(fincore ${SOURCES})

# Platform-specific settings
if(WIN32)
    target_link_libraries(fincore ws2_32 winmm)
else()
    target_link_libraries(fincore pthread)
endif()

# HTTP API server (serves the web/ net-banking frontend + JSON endpoints).
# Builds on both Windows (WinSock) and Linux/macOS (BSD sockets + pthreads) —
# see src/httpserver.cpp for the platform split.
set(SERVER_SOURCES
    src/server_main.cpp
    src/httpserver.cpp
    src/account.cpp
    src/transaction.cpp
    src/frauddetection.cpp
    src/server.cpp
)

add_executable(fincore_server ${SERVER_SOURCES})

if(WIN32)
    target_link_libraries(fincore_server ws2_32 winmm)
else()
    target_link_libraries(fincore_server pthread)
endif()

# Create build directories if they don't exist
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/database)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/logs)

# Copy database and logs directories to build
add_custom_command(TARGET fincore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/database"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/logs"
)

# Print build info
message(STATUS "Building Fincore Banking System")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Build Type: ${CMAKE_BUILD_TYPE}")
