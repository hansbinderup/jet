# Benchmarks for the C++ runtime; see bench/README.md.
#   python3 generator/generate.py cpp
#   cmake -S bench/cpp -B build/bench-cpp -DCMAKE_BUILD_TYPE=Release && cmake --build build/bench-cpp
#   build/bench-cpp/bench-cpp bench/cases
cmake_minimum_required(VERSION 3.16)
project(jet_bench CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
# Where the generated jet/jet.hpp is; CI points this at main's runtime to compare.
set(JET_INCLUDE_DIR ${JET_ROOT}/dist/cpp/include CACHE PATH "Directory holding jet/jet.hpp")

include(FetchContent)
find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

find_package(benchmark 1.8 QUIET)
if(NOT benchmark_FOUND)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(benchmark URL https://github.com/google/benchmark/archive/refs/tags/v1.9.4.tar.gz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(benchmark)
endif()

add_executable(bench-cpp bench.cpp)
target_include_directories(bench-cpp PRIVATE ${JET_INCLUDE_DIR})
target_link_libraries(bench-cpp PRIVATE nlohmann_json::nlohmann_json benchmark::benchmark)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(bench-cpp PRIVATE -Wall -Wextra)
endif()
