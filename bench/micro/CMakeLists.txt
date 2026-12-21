# Benchmarks for micro-jet, the C runtime for microcontrollers; see bench/README.md.
#   python3 generator/generate.py c-micro
#   cmake -S bench/micro -B build/bench-micro -DCMAKE_BUILD_TYPE=Release && cmake --build build/bench-micro
#   build/bench-micro/bench-micro bench/cases
# micro-jet itself is C99 (impl.c); only the harness is C++, to read the case files.
cmake_minimum_required(VERSION 3.16)
project(jet_bench_micro C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
# Where the generated microjet.h is; CI points this at main's runtime to compare.
set(MICROJET_INCLUDE_DIR ${JET_ROOT}/dist/c-micro CACHE PATH "Directory holding microjet.h")

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  include(FetchContent)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

add_executable(bench-micro bench.cpp impl.c)
target_include_directories(bench-micro PRIVATE ${MICROJET_INCLUDE_DIR})
target_link_libraries(bench-micro PRIVATE nlohmann_json::nlohmann_json)
if(NOT MSVC)
  target_link_libraries(bench-micro PRIVATE m)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(bench-micro PRIVATE -Wall -Wextra)
endif()
