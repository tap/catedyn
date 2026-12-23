# Copyright 2026 Timothy Place
#
# catedyn's build: the library over catenae's targets, catenae taken from a checkout at the pin
# (cmake/catedyn_catenae.cmake), and its battery made with the test support catenae offers
# (catenae's cmake/catenae_testing.cmake): its images, the compile-fail cases and the link
# cases at the two check levels; the examples' programs; and its C ABI, under the prefix catedyn_c_.
cmake_minimum_required(VERSION 3.25)
project(catedyn VERSION 0.0.0 LANGUAGES CXX)

option(CATEDYN_BUILD_TESTS "Build catedyn's battery" ${PROJECT_IS_TOP_LEVEL})
option(CATEDYN_BUILD_EXAMPLES "Build the examples' programs, and run them with the battery" ${PROJECT_IS_TOP_LEVEL})
option(CATEDYN_BUILD_CAPI "Build the C ABI from capi/catedyn_manifest.h, and its shared target on a host"
       ${PROJECT_IS_TOP_LEVEL})
option(CATEDYN_BUILD_BENCH "Build the ratchet's workloads of the dynamics, counted beside catenae's (bench/)" OFF)

# The standard and the flags, as catenae's own build has them: no exceptions and no RTTI anywhere,
# the test framework included.
if(PROJECT_IS_TOP_LEVEL)
    set(CATENAE_CXX_STANDARD 17 CACHE STRING "C++ standard: 17, 20 or 23")
    set(CMAKE_CXX_STANDARD ${CATENAE_CXX_STANDARD})
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    if(MSVC)
        string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/EHs-c-;/GR->")
        add_compile_definitions(_HAS_EXCEPTIONS=0)
    else()
        add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>")
    endif()
endif()

include(cmake/catedyn_catenae.cmake)

# The library: its headers, and the designers compiled once.
add_library(catedyn_headers INTERFACE)
target_include_directories(catedyn_headers INTERFACE "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>")

add_library(catedyn STATIC src/broadcast_design.cpp src/dynamics_design.cpp src/gate_design.cpp)
add_library(catedyn::catedyn ALIAS catedyn)
target_link_libraries(catedyn PUBLIC catenae::catenae catedyn_headers
                              PRIVATE catenae::library_warnings catenae::no_exceptions catenae::contraction)
if(NOT MSVC)
    target_compile_options(catedyn PRIVATE -ffunction-sections -fdata-sections)
endif()

if(CATEDYN_BUILD_TESTS OR CATEDYN_BUILD_EXAMPLES OR CATEDYN_BUILD_BENCH)
    enable_testing()
endif()
if(CATEDYN_BUILD_TESTS)
    add_subdirectory(tests)
endif()
if(CATEDYN_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
if(CATEDYN_BUILD_CAPI)
    add_subdirectory(capi)
endif()
if(CATEDYN_BUILD_BENCH)
    add_subdirectory(bench)
endif()

# Every hosted battery image, built by one target, catedyn_test_images, and listed one path to a line
# in catedyn_test_images.txt: the site's requirement pages report the results of the tests that cite
# them, whichever image holds them (catenae's scripts/build_site.sh, the docs job), as catenae's own.
get_property(_catedyn_images GLOBAL PROPERTY CATENAE_TEST_IMAGES)
if(_catedyn_images AND NOT CMAKE_CROSSCOMPILING)
    add_custom_target(catedyn_test_images)
    add_dependencies(catedyn_test_images ${_catedyn_images})
    set(_catedyn_paths "")
    foreach(_image IN LISTS _catedyn_images)
        string(APPEND _catedyn_paths "$<TARGET_FILE:${_image}>\n")
    endforeach()
    get_property(_catedyn_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_catedyn_multi_config)
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/catedyn_test_images.txt" CONTENT "${_catedyn_paths}")
    else()
        file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/catedyn_test_images.txt" CONTENT "${_catedyn_paths}")
    endif()
endif()
