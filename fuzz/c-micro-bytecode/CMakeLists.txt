# libFuzzer harness for micro-jet's bytecode loader and compiler, built with ASan and UBSan.
# Needs clang.
#   python3 generator/generate.py c-micro
#   CC=clang CXX=clang++ cmake -S fuzz/c-micro-bytecode -B build/fuzz-c-micro-bytecode
#   cmake --build build/fuzz-c-micro-bytecode
#   scripts/fuzz.sh c-micro-bytecode 60
cmake_minimum_required(VERSION 3.16)
project(jet_fuzz_micro_bytecode CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

set(JET_FUZZ_FLAGS -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
add_executable(fuzz-c-micro-bytecode fuzz.cpp)
target_include_directories(fuzz-c-micro-bytecode PRIVATE ${JET_ROOT}/dist/c-micro)
target_compile_options(fuzz-c-micro-bytecode PRIVATE ${JET_FUZZ_FLAGS})
target_link_options(fuzz-c-micro-bytecode PRIVATE ${JET_FUZZ_FLAGS})

# Compiles the shared seeds to bytecode (scripts/fuzz.sh runs it before fuzzing).
add_executable(make-bytecode-seeds make-seeds.cpp)
target_include_directories(make-bytecode-seeds PRIVATE ${JET_ROOT}/dist/c-micro)
