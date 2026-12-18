# A tiny app that consumes the packaged library, used by CI to check the package.
#   -DJET_TARBALL=/path/jet-cpp-X.Y.Z.tar.gz   pull Jet in with FetchContent
#   (otherwise)                                 find an installed Jet with find_package
cmake_minimum_required(VERSION 3.14)
project(jet_example CXX)

include(FetchContent)
if(DEFINED JET_TARBALL)
  FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
  FetchContent_Declare(jet URL ${JET_TARBALL})
  FetchContent_MakeAvailable(json jet)
else()
  find_package(jet REQUIRED)
endif()

add_executable(example main.cpp)
target_link_libraries(example PRIVATE jet::jet)

enable_testing()
add_test(NAME example COMMAND example)
