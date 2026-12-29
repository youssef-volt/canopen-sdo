cmake_minimum_required(VERSION 3.16)
project(canopen_sdo CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

add_library(canopen_core
  src/frame.cpp
  src/bus.cpp
  src/slave.cpp
  src/client.cpp
)
target_include_directories(canopen_core PUBLIC include)

add_executable(canopen-sdo cmd/main.cpp)
target_link_libraries(canopen-sdo PRIVATE canopen_core)

enable_testing()
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(test_sdo test/test_sdo.cpp)
target_link_libraries(test_sdo PRIVATE canopen_core GTest::gtest_main)

add_test(NAME sdo COMMAND test_sdo)
add_test(NAME cli_simulate COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/test/cli_simulate.sh $<TARGET_FILE:canopen-sdo>)
