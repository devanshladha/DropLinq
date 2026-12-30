cmake_minimum_required(VERSION 3.20)
project(lanshare_core CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.15.2)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(json googletest)

add_library(protocol src/protocol/protocol.cpp)
target_include_directories(protocol PUBLIC src)
target_link_libraries(protocol PUBLIC nlohmann_json::nlohmann_json)

enable_testing()
add_executable(protocol_test tests/protocol.test.cpp)
target_link_libraries(protocol_test PRIVATE protocol GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(protocol_test)

find_package(Threads REQUIRED)
FetchContent_Declare(asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.tar.gz)
FetchContent_MakeAvailable(asio)
add_executable(lanshare cli/main.cpp)
target_include_directories(lanshare PRIVATE ${asio_SOURCE_DIR}/asio/include)
target_link_libraries(lanshare PRIVATE protocol Threads::Threads)