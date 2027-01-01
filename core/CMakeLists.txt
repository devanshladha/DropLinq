cmake_minimum_required(VERSION 3.20)
project(lanshare_core C CXX ASM)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(asio
  URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-30-2.tar.gz)
FetchContent_Declare(blake3
  URL https://github.com/BLAKE3-team/BLAKE3/archive/refs/tags/1.5.4.tar.gz
  SOURCE_SUBDIR c)
FetchContent_MakeAvailable(json asio blake3)
find_package(Threads REQUIRED)

add_library(protocol STATIC src/protocol/protocol.cpp)
target_include_directories(protocol PUBLIC src)
target_link_libraries(protocol PUBLIC nlohmann_json::nlohmann_json)

add_library(engine STATIC src/transfer/engine.cpp)
target_include_directories(engine PRIVATE ${asio_SOURCE_DIR}/asio/include)
target_link_libraries(engine PUBLIC protocol PRIVATE Threads::Threads blake3)

# Tests and the command-line tool only when building core/ on its own.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  add_executable(lanshare cli/main.cpp)
  target_link_libraries(lanshare PRIVATE engine)

  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(protocol_test tests/protocol_test.cpp)
  target_link_libraries(protocol_test PRIVATE protocol GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(protocol_test)
endif()