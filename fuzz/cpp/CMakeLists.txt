# libFuzzer harness for the C++ runtime, built with ASan and UBSan. Needs clang.
#   python3 generator/generate.py cpp
#   CXX=clang++ cmake -S fuzz/cpp -B build/fuzz-cpp && cmake --build build/fuzz-cpp
#   scripts/fuzz.sh cpp 60
cmake_minimum_required(VERSION 3.16)
project(jet_fuzz CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  include(FetchContent)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

set(JET_FUZZ_FLAGS -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
add_executable(fuzz-cpp fuzz.cpp)
target_include_directories(fuzz-cpp PRIVATE ${JET_ROOT}/dist/cpp/include)
target_link_libraries(fuzz-cpp PRIVATE nlohmann_json::nlohmann_json)
target_compile_options(fuzz-cpp PRIVATE ${JET_FUZZ_FLAGS})
target_link_options(fuzz-cpp PRIVATE ${JET_FUZZ_FLAGS})
