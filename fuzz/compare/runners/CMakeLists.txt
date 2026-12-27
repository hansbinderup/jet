# The C++ and micro-jet runners for fuzz/compare/compare.py, which builds them.
cmake_minimum_required(VERSION 3.16)
project(jet_fuzz_compare CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(DIST ${CMAKE_CURRENT_SOURCE_DIR}/../../../dist)

add_executable(compare-cpp cpp.cpp)
target_include_directories(compare-cpp PRIVATE ${DIST}/cpp/include)
add_executable(compare-c-micro micro.cpp)
target_include_directories(compare-c-micro PRIVATE ${DIST}/cpp/include ${DIST}/c-micro)
