# Jet with nlohmann/json. Only this example uses nlohmann/json, Jet itself doesn't. From the repository's root:
#   python3 generator/generate.py cpp
#   cmake -S examples/nlohmann-json -B build/nlohmann-json && cmake --build build/nlohmann-json
#   ctest --test-dir build/nlohmann-json --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(jet_nlohmann_json CXX)

find_package(nlohmann_json 3.11 QUIET)
if(NOT nlohmann_json_FOUND)
  include(FetchContent)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  FetchContent_MakeAvailable(json)
endif()

add_executable(example main.cpp)
add_executable(mapping test.cpp)
foreach(name example mapping)
  target_compile_features(${name} PRIVATE cxx_std_17)
  # The header generated in this repository. In your app, link jet::jet instead (docs/languages/cpp.md).
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../dist/cpp/include)
  target_link_libraries(${name} PRIVATE nlohmann_json::nlohmann_json)
endforeach()

enable_testing()
add_test(NAME example COMMAND example WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/..)
set_tests_properties(example PROPERTIES PASS_REGULAR_EXPRESSION "^fee 39, total 271\nfee 39, total 271\n$")
add_test(NAME mapping COMMAND mapping)
