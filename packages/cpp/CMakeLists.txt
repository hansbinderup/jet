# Jet for C++: a header-only library, jet::jet. Its only dependency is nlohmann/json.
#
# This file is shipped in the jet-cpp-<version>.tar.gz release asset, next to
# include/jet/jet.hpp. Use it with FetchContent, add_subdirectory, or install it
# and use find_package(jet). See docs/languages/cpp.md.
cmake_minimum_required(VERSION 3.14)
project(jet VERSION 0.2.2 LANGUAGES CXX) # x-release-please-version

include(GNUInstallDirs)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(JET_IS_TOP_LEVEL ON)
else()
  set(JET_IS_TOP_LEVEL OFF)
endif()
option(JET_INSTALL "Add install rules and a jetConfig.cmake package" ${JET_IS_TOP_LEVEL})

# Use the app's nlohmann_json target when it already has one (FetchContent,
# add_subdirectory), otherwise find an installed one.
if(NOT TARGET nlohmann_json::nlohmann_json)
  find_package(nlohmann_json 3.11 REQUIRED)
endif()

add_library(jet INTERFACE)
add_library(jet::jet ALIAS jet)
target_include_directories(jet INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(jet INTERFACE nlohmann_json::nlohmann_json)
target_compile_features(jet INTERFACE cxx_std_17)

if(JET_INSTALL)
  include(CMakePackageConfigHelpers)
  set(JET_CMAKE_DIR ${CMAKE_INSTALL_DATADIR}/cmake/jet)

  install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(TARGETS jet EXPORT jetTargets)
  install(EXPORT jetTargets NAMESPACE jet:: DESTINATION ${JET_CMAKE_DIR})

  configure_package_config_file(cmake/jetConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/jetConfig.cmake
    INSTALL_DESTINATION ${JET_CMAKE_DIR})
  # Before 1.0 a minor release may break things, so only the same minor version matches.
  write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/jetConfigVersion.cmake
    COMPATIBILITY SameMinorVersion
    ARCH_INDEPENDENT)
  install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/jetConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/jetConfigVersion.cmake
    DESTINATION ${JET_CMAKE_DIR})
endif()
