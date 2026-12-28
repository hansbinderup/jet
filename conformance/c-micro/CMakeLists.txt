# Builds the micro-jet conformance runner against the generated runtime.
#   python3 generator/generate.py c-micro
#   cmake -S conformance/c-micro -B build/c-micro && cmake --build build/c-micro && ctest --test-dir build/c-micro --output-on-failure
# The runtime itself is C99 (impl.c); only the runner is C++, to read the case files.
cmake_minimum_required(VERSION 3.16)
project(jet_micro_conformance C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  include(FetchContent)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

find_package(Threads REQUIRED)

# -DJET_SANITIZE=ON builds with AddressSanitizer and UndefinedBehaviorSanitizer (gcc or clang).
option(JET_SANITIZE "Build with ASan and UBSan" OFF)
# -DJET_TSAN=ON builds with ThreadSanitizer instead, for run-c-micro --threads (scripts/test-threads.sh).
option(JET_TSAN "Build with ThreadSanitizer" OFF)
if(JET_TSAN)
  add_compile_options(-fsanitize=thread -g -O1)
  add_link_options(-fsanitize=thread)
endif()

add_library(microjet STATIC impl.c)
target_include_directories(microjet PUBLIC ${JET_ROOT}/dist/c-micro)
if(NOT MSVC)
  target_link_libraries(microjet PUBLIC m)
endif()

add_executable(run-c-micro run.cpp)
target_link_libraries(run-c-micro PRIVATE microjet nlohmann_json::nlohmann_json Threads::Threads)

add_executable(api-test api_test.c)
target_link_libraries(api-test PRIVATE microjet Threads::Threads)

# The same runner with runs that take 64-byte chunks from the allocator, so that values span
# many chunks (run it with --alloc).
add_library(microjet-small-chunks STATIC impl.c)
target_include_directories(microjet-small-chunks PUBLIC ${JET_ROOT}/dist/c-micro)
target_compile_definitions(microjet-small-chunks PRIVATE MICROJET_CHUNK_SIZE=64 MICROJET_LOAD_SIZE=64)
if(NOT MSVC)
  target_link_libraries(microjet-small-chunks PUBLIC m)
endif()
add_executable(run-c-micro-small-chunks run.cpp)
target_link_libraries(run-c-micro-small-chunks PRIVATE microjet-small-chunks nlohmann_json::nlohmann_json Threads::Threads)

foreach(target microjet run-c-micro api-test microjet-small-chunks run-c-micro-small-chunks)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
  elseif(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
  endif()
  if(JET_SANITIZE)
    set(JET_SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
    target_compile_options(${target} PRIVATE ${JET_SANITIZE_FLAGS})
    target_link_options(${target} PRIVATE ${JET_SANITIZE_FLAGS})
  endif()
endforeach()
# The small-stack test checks that nothing recurses; sanitizers make every frame bigger.
if(JET_SANITIZE)
  target_compile_definitions(api-test PRIVATE MICROJET_TEST_STACK=262144)
endif()

enable_testing()
add_test(NAME conformance COMMAND run-c-micro ${JET_ROOT}/conformance/cases)
add_test(NAME api COMMAND api-test)
add_test(NAME conformance-alloc COMMAND run-c-micro ${JET_ROOT}/conformance/cases --alloc)
add_test(NAME conformance-bytecode COMMAND run-c-micro ${JET_ROOT}/conformance/cases --write-bytecode ${CMAKE_CURRENT_BINARY_DIR}/bytecode)
set_tests_properties(conformance-bytecode PROPERTIES FIXTURES_SETUP bytecode)
add_test(NAME conformance-small-chunks COMMAND run-c-micro-small-chunks ${JET_ROOT}/conformance/cases --alloc)

# A device that loads only bytecode: the minimal preset without the JSON rule loader, running the
# cases on the bytecode the full build compiled above.
add_library(microjet-bytecode-only STATIC impl.c)
target_include_directories(microjet-bytecode-only PUBLIC ${JET_ROOT}/dist/c-micro)
target_compile_definitions(microjet-bytecode-only PUBLIC MICROJET_PRESET=MICROJET_PRESET_MINIMAL MICROJET_LOAD_JSON=0)
if(NOT MSVC)
  target_link_libraries(microjet-bytecode-only PUBLIC m)
endif()
add_executable(run-c-micro-bytecode-only run.cpp)
target_link_libraries(run-c-micro-bytecode-only PRIVATE microjet-bytecode-only nlohmann_json::nlohmann_json Threads::Threads)
foreach(target microjet-bytecode-only run-c-micro-bytecode-only)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
  elseif(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
  endif()
endforeach()
add_test(NAME bytecode-only COMMAND run-c-micro-bytecode-only ${JET_ROOT}/conformance/cases --bytecode-dir ${CMAKE_CURRENT_BINARY_DIR}/bytecode)
set_tests_properties(bytecode-only PROPERTIES FIXTURES_REQUIRED bytecode)

# The C++ wrapper, built the way a microcontroller app would build it: no exceptions, no RTTI.
add_executable(wrapper-test wrapper_test.cpp)
target_include_directories(wrapper-test PRIVATE ${JET_ROOT}/langs/c-micro)
target_link_libraries(wrapper-test PRIVATE microjet)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(wrapper-test PRIVATE -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -Wshadow -Werror)
elseif(MSVC)
  target_compile_options(wrapper-test PRIVATE /W4 /WX /GR-)
endif()
if(JET_SANITIZE)
  target_compile_options(wrapper-test PRIVATE ${JET_SANITIZE_FLAGS})
  target_link_options(wrapper-test PRIVATE ${JET_SANITIZE_FLAGS})
endif()
add_test(NAME wrapper COMMAND wrapper-test)
