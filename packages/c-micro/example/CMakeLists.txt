# A tiny app that consumes the packaged library, used by CI to check the package.
#   -DMICROJET_TARBALL=/path/jet-micro-X.Y.Z.tar.gz   pull micro-jet in with FetchContent
#   (otherwise)                                           find an installed micro-jet with find_package
cmake_minimum_required(VERSION 3.14)
project(microjet_example C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
if(DEFINED MICROJET_TARBALL)
  FetchContent_Declare(microjet URL ${MICROJET_TARBALL})
  FetchContent_MakeAvailable(microjet)
else()
  find_package(microjet REQUIRED)
endif()

add_executable(example main.cpp)
target_link_libraries(example PRIVATE microjet::microjet)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(example PRIVATE -fno-exceptions -fno-rtti)
endif()

enable_testing()
add_test(NAME example COMMAND example)
