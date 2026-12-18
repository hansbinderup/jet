# Builds the C++ conformance runner against the generated runtime.
#   python3 generator/generate.py cpp
#   cmake -S conformance/cpp -B build/cpp && cmake --build build/cpp && ctest --test-dir build/cpp --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(jet_conformance CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  include(FetchContent)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

add_executable(run-cpp run.cpp)
target_include_directories(run-cpp PRIVATE ${JET_ROOT}/dist/cpp/include)
target_link_libraries(run-cpp PRIVATE nlohmann_json::nlohmann_json)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(run-cpp PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
elseif(MSVC)
  target_compile_options(run-cpp PRIVATE /W4 /WX /permissive-)
endif()

# -DJET_SANITIZE=ON builds with AddressSanitizer and UndefinedBehaviorSanitizer (gcc or clang),
# so memory errors and undefined behaviour fail the suite. CI runs it with clang.
option(JET_SANITIZE "Build with ASan and UBSan" OFF)
if(JET_SANITIZE)
  set(JET_SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
  target_compile_options(run-cpp PRIVATE ${JET_SANITIZE_FLAGS})
  target_link_options(run-cpp PRIVATE ${JET_SANITIZE_FLAGS})
endif()

enable_testing()
add_test(NAME conformance COMMAND run-cpp ${JET_ROOT}/conformance/cases)
