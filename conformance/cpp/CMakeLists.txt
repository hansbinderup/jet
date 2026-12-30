# Builds the C++ conformance runner against the generated runtime.
#   python3 generator/generate.py cpp
#   cmake -S conformance/cpp -B build/cpp && cmake --build build/cpp && ctest --test-dir build/cpp --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(jet_conformance CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

add_library(options INTERFACE)
target_include_directories(options INTERFACE ${JET_ROOT}/dist/cpp/include)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(options INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Werror)
elseif(MSVC)
  target_compile_options(options INTERFACE /W4 /WX /permissive-)
endif()

# -DJET_SANITIZE=ON builds with AddressSanitizer and UndefinedBehaviorSanitizer (gcc or clang),
# so memory errors and undefined behaviour fail the suite. CI runs it with clang.
option(JET_SANITIZE "Build with ASan and UBSan" OFF)
if(JET_SANITIZE)
  set(JET_SANITIZE_FLAGS -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
  target_compile_options(options INTERFACE ${JET_SANITIZE_FLAGS})
  target_link_options(options INTERFACE ${JET_SANITIZE_FLAGS})
endif()

# -DJET_TSAN=ON builds with ThreadSanitizer instead, for run-cpp --threads (scripts/test-threads.sh).
option(JET_TSAN "Build with ThreadSanitizer" OFF)
if(JET_TSAN)
  target_compile_options(options INTERFACE -fsanitize=thread -g -O1)
  target_link_options(options INTERFACE -fsanitize=thread)
endif()

find_package(Threads REQUIRED)
target_link_libraries(options INTERFACE Threads::Threads)

foreach(name run json-test)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE options)
endforeach()
set_target_properties(run PROPERTIES OUTPUT_NAME run-cpp)

# A copy of the header as another release would have it, for two-releases.cpp.
set(JET_OTHER ${CMAKE_CURRENT_BINARY_DIR}/other-release)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${JET_ROOT}/dist/cpp/include/jet/jet.hpp)
file(READ ${JET_ROOT}/dist/cpp/include/jet/jet.hpp header)
string(REGEX REPLACE "#define JET_RELEASE [a-z0-9_]+" "#define JET_RELEASE v0_0_1" header "${header}")
string(REPLACE "const char* VERSION = \"1\"" "const char* VERSION = \"other\"" header "${header}")
file(WRITE ${JET_OTHER}/jet/jet.hpp "${header}")
add_library(theirs OBJECT two-releases.cpp)
target_compile_definitions(theirs PRIVATE THEIRS)
target_include_directories(theirs BEFORE PRIVATE ${JET_OTHER})
target_link_libraries(theirs PRIVATE options)
add_executable(two-releases two-releases.cpp $<TARGET_OBJECTS:theirs>)
target_link_libraries(two-releases PRIVATE options)

enable_testing()
add_test(NAME conformance COMMAND run ${JET_ROOT}/conformance/cases)
add_test(NAME json COMMAND json-test)
add_test(NAME two-releases COMMAND two-releases)
