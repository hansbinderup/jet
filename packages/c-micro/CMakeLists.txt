# micro-jet: Jet for microcontrollers, a C99 library, microjet::microjet, with a C++17 wrapper.
# No malloc and no recursion: the app passes in every buffer.
#
# This file is shipped in the jet-micro-<version>.tar.gz release asset, next to
# include/microjet/microjet.h and microjet.hpp. Use it with FetchContent, add_subdirectory
# (ESP-IDF and other CMake-based SDKs included), or install it and use find_package(microjet).
cmake_minimum_required(VERSION 3.14)
project(microjet VERSION 0.6.0 LANGUAGES C) # x-release-please-version

include(GNUInstallDirs)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(MICROJET_IS_TOP_LEVEL ON)
else()
  set(MICROJET_IS_TOP_LEVEL OFF)
endif()
option(MICROJET_INSTALL "Add install rules and a microjetConfig.cmake package" ${MICROJET_IS_TOP_LEVEL})
option(MICROJET_ERROR_STRINGS "Keep error messages (turn off to save flash)" ON)
set(MICROJET_PRESET FULL CACHE STRING "Features to build in: FULL, NUMERIC (no strings or dates) or MINIMAL (bool and int)")
set_property(CACHE MICROJET_PRESET PROPERTY STRINGS FULL NUMERIC MINIMAL)
if(NOT MICROJET_PRESET MATCHES "^(FULL|NUMERIC|MINIMAL)$")
  message(FATAL_ERROR "MICROJET_PRESET must be FULL, NUMERIC or MINIMAL, not '${MICROJET_PRESET}'")
endif()

add_library(microjet STATIC src/microjet.c)
add_library(microjet::microjet ALIAS microjet)
target_include_directories(microjet PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(microjet PUBLIC c_std_99)
# Single features can be turned on or off on top of the preset, after adding this directory:
#   target_compile_definitions(microjet PUBLIC MICROJET_DATES=0)
target_compile_definitions(microjet PUBLIC MICROJET_PRESET=MICROJET_PRESET_${MICROJET_PRESET})
if(NOT MICROJET_ERROR_STRINGS)
  target_compile_definitions(microjet PUBLIC MICROJET_ERROR_STRINGS=0)
endif()
find_library(MICROJET_LIBM m)
if(MICROJET_LIBM)
  target_link_libraries(microjet PUBLIC m)
endif()

if(MICROJET_INSTALL)
  include(CMakePackageConfigHelpers)
  set(MICROJET_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/microjet)

  install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(TARGETS microjet EXPORT microjetTargets)
  install(EXPORT microjetTargets NAMESPACE microjet:: DESTINATION ${MICROJET_CMAKE_DIR})

  configure_package_config_file(cmake/microjetConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/microjetConfig.cmake
    INSTALL_DESTINATION ${MICROJET_CMAKE_DIR})
  # Before 1.0 a minor release may break things, so only the same minor version matches.
  write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/microjetConfigVersion.cmake
    COMPATIBILITY SameMinorVersion)
  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/microjetConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/microjetConfigVersion.cmake
    DESTINATION ${MICROJET_CMAKE_DIR})
endif()
