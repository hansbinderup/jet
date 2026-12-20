# Builds one of the site's micro-jet programs (demo/micro/<EXAMPLE>) as a Zephyr app, with the
# rules from demo/runtimes built in as C arrays. demo/check-micro.mjs builds and runs each one:
#   west build -b native_sim/native/64 demo/micro/app -- -DEXAMPLE=fixed-buffer.c
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(jet_micro_example)

if(NOT EXAMPLE)
  message(FATAL_ERROR "Pass -DEXAMPLE=<file in demo/micro>, such as fixed-buffer.c")
endif()
target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../${EXAMPLE})

foreach(rule shipping split typo limits)
  generate_inc_file_for_target(app ${CMAKE_CURRENT_LIST_DIR}/../../runtimes/${rule}.jet.json
    ${ZEPHYR_BINARY_DIR}/include/generated/rules/${rule}.jet.json.inc)
endforeach()
