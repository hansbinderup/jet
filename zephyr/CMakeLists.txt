# micro-jet as a Zephyr module. CONFIG_JET_MICRO=y generates microjet.h from this checkout (the
# generator needs only Python, which Zephyr already has) and builds it as the jet_micro library,
# with the features chosen in Kconfig.
# Copyright (c) 2026 Hans Binderup. SPDX-License-Identifier: MIT
if(CONFIG_JET_MICRO)
  get_filename_component(JET_ROOT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
  set(JET_MICRO_GEN ${CMAKE_BINARY_DIR}/jet-micro)

  # Generate again when the generator, the spec or the C sources change.
  file(GLOB JET_MICRO_GEN_INPUTS CONFIGURE_DEPENDS
    ${JET_ROOT}/generator/*.py ${JET_ROOT}/spec/*.json ${JET_ROOT}/langs/c-micro/*)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${JET_MICRO_GEN_INPUTS})
  execute_process(
    COMMAND ${PYTHON_EXECUTABLE} ${JET_ROOT}/generator/generate.py --out ${JET_MICRO_GEN} c-micro
    RESULT_VARIABLE result
    OUTPUT_QUIET
    ERROR_VARIABLE error)
  if(result)
    message(FATAL_ERROR "micro-jet: generating microjet.h failed:\n${error}")
  endif()
  configure_file(${JET_MICRO_GEN}/c-micro/microjet.h ${JET_MICRO_GEN}/include/microjet/microjet.h COPYONLY)
  configure_file(${JET_ROOT}/langs/c-micro/microjet.hpp ${JET_MICRO_GEN}/include/microjet/microjet.hpp COPYONLY)

  # Kconfig to MICROJET_* flags, for the library and for the app, which sees the same header.
  if(CONFIG_JET_MICRO_PRESET_MINIMAL)
    set(preset MINIMAL)
  elseif(CONFIG_JET_MICRO_PRESET_NUMERIC)
    set(preset NUMERIC)
  else()
    set(preset FULL)
  endif()
  set(defines MICROJET_PRESET=MICROJET_PRESET_${preset})
  foreach(feature DOUBLES STRINGS LISTS DATES HOST_FUNCTIONS ALLOCATOR ERROR_STRINGS LOAD_JSON BYTECODE VERIFY)
    if(CONFIG_JET_MICRO_${feature})
      list(APPEND defines MICROJET_${feature}=1)
    else()
      list(APPEND defines MICROJET_${feature}=0)
    endif()
  endforeach()
  if(CONFIG_JET_MICRO_ALLOCATOR)
    list(APPEND defines
      MICROJET_CHUNK_SIZE=${CONFIG_JET_MICRO_CHUNK_SIZE}
      MICROJET_LOAD_SIZE=${CONFIG_JET_MICRO_LOAD_SIZE})
  endif()
  # No std::pmr adapter on Zephyr: <memory_resource> drags in host threading headers on
  # native_sim, and an allocator over a k_heap is a few lines (docs/languages/micro.md).
  list(APPEND defines MICROJET_PMR=0)
  zephyr_compile_definitions(${defines})
  zephyr_include_directories(${JET_MICRO_GEN}/include)

  zephyr_library_named(jet_micro)
  zephyr_library_sources(${CMAKE_CURRENT_LIST_DIR}/microjet.c)
endif()
