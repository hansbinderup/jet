# jet-cli: the Jet command line tool (for now: compile rules to micro-jet bytecode).
#   python3 generator/generate.py c-micro
#   cmake -S tools/jet-cli -B build/jet-cli && cmake --build build/jet-cli
cmake_minimum_required(VERSION 3.16)
project(jet_cli C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JET_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# micro-jet with every feature (the full preset is the default), so any rule a device can run compiles.
add_executable(jet-cli main.cpp impl.c)
target_include_directories(jet-cli PRIVATE ${JET_ROOT}/dist/c-micro ${JET_ROOT}/langs/c-micro)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(main.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()
if(NOT MSVC)
  target_link_libraries(jet-cli PRIVATE m)
endif()

include(GNUInstallDirs)
install(TARGETS jet-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
