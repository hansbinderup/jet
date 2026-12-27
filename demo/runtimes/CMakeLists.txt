# Builds the C++ examples shown in the sandbox's "Use it" view against the generated header.
# demo/check-runtimes.mjs cpp configures, builds and runs them; see demo/README.md.
cmake_minimum_required(VERSION 3.16)
project(jet_runtime_examples CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

file(GLOB examples CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
foreach(source ${examples})
  get_filename_component(name ${source} NAME_WE)
  add_executable(${name} ${source})
  target_include_directories(${name} PRIVATE ${JET_ROOT}/dist/cpp/include)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
  endif()
endforeach()
