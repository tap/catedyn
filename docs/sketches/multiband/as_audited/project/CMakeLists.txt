# Copyright 2026 Timothy Place
#
# Throwaway (docs/sketches/multiband): the sketch the multiband compressor's design takes its numbers
# from, a project of its own over three things it takes by path: catedyn's tree, which adds the
# catenae checkout, and catenae's own multiband sketch in that checkout (its headers, its two compiled
# files and its tests' support). build.sh configures and builds it; README.md says how.
#
# A part is a directory beside this file with a CMakeLists.txt of its own (tests, measure, count). This
# file includes each one it is asked for, or each it finds, so a part is added by adding files in
# its own directory. A part calls the functions below and nothing else is asked of it.
#
#   mb_add_tests(<part> SOURCES <src>... [TIMEOUT <s>] [EMULATED_TIMEOUT <s>])
#                                   the part's GoogleTest image, mb_<part>_tests, over catenae's test
#                                   support, its tests named <part>.<suite>.<test>
#   mb_add_program(<part> <name> SOURCES <src>... [DEFINITIONS <def>...] [RUN])
#                                   a program that prints what it measures, mb_<part>_<name>,
#                                   contraction off; with RUN a test on the host that passes at 0
#   mb_add_workload(<part> <name> SOURCES <src>... [DEFINITIONS <def>...])
#                                   a counted workload, mb_icount_<name>, at the compiler's default
#                                   contraction as catenae's and catedyn's rows of header stages are
#
# Each target of a part is a dependency of mb_part_<part>, each workload of mb_rows_<part> besides, and each
# of its tests carries the label <part>.
cmake_minimum_required(VERSION 3.25)
project(multiband_compressor_sketch LANGUAGES CXX)

get_filename_component(_mb_catedyn "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
get_filename_component(_mb_catenae "${_mb_catedyn}/../catenae" ABSOLUTE)
set(CATENAE_ROOT "${_mb_catenae}" CACHE PATH "the catenae checkout, which holds docs/sketches/multiband")
set(CATEDYN_ROOT "${_mb_catedyn}" CACHE PATH "the catedyn tree: this one, or a copy with patch/reduction.patch applied")
set(MB_CATENAE_SKETCH "${CATENAE_ROOT}/docs/sketches/multiband")
if(NOT EXISTS "${MB_CATENAE_SKETCH}/include/sketch/multiband.h")
    message(FATAL_ERROR "CATENAE_ROOT ('${CATENAE_ROOT}') holds no docs/sketches/multiband")
endif()

# The standard and the flags, as catedyn's own build has them where it is the top.
set(CATENAE_CXX_STANDARD 17 CACHE STRING "C++ standard: 17, 20 or 23")
set(CMAKE_CXX_STANDARD ${CATENAE_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>")

# catedyn, its library alone, over the checkout as it stands: the pin is an ancestor of it.
set(CATENAE_TEST_SUPPORT ON)
foreach(_mb_off IN ITEMS CATEDYN_BUILD_TESTS CATEDYN_BUILD_EXAMPLES CATEDYN_BUILD_CAPI CATEDYN_BUILD_BENCH CATEDYN_CHECK_PIN)
    set(${_mb_off} OFF CACHE BOOL "" FORCE)
endforeach()
set(CATEDYN_CATENAE_ROOT "${CATENAE_ROOT}" CACHE PATH "" FORCE)
add_subdirectory("${CATEDYN_ROOT}" catedyn)
enable_testing()
find_package(Python3 COMPONENTS Interpreter REQUIRED)

# What every target here is compiled with: the three sets a sketch is clean under, as errors.
add_library(mb_warnings INTERFACE)
target_compile_options(mb_warnings INTERFACE
    "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Werror=all;-Werror=extra;-Werror=pedantic>")

# catenae's sketch: its headers and the crossover's designer, contraction off as its own build has
# them. A system include: its warnings are its own build's.
add_library(catenae_sketch STATIC "${MB_CATENAE_SKETCH}/src/nodes.cpp"
                                  "${MB_CATENAE_SKETCH}/crossover/crossover_design.cpp")
target_include_directories(catenae_sketch SYSTEM PUBLIC "${MB_CATENAE_SKETCH}/include")
target_link_libraries(catenae_sketch PUBLIC catenae::catenae PRIVATE catenae::contraction)

# The sketch: headers alone, over catedyn and catenae's sketch.
add_library(mb INTERFACE)
target_include_directories(mb INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(mb INTERFACE catedyn catenae_sketch)

# Whether the tree has patch/reduction.patch: the observer as a member (tests/test_observer.cpp).
file(STRINGS "${CATEDYN_ROOT}/include/catedyn/compressor.h" _mb_observer REGEX "reduction_db\\(const state&")
if(_mb_observer)
    target_compile_definitions(mb INTERFACE MB_HAS_REDUCTION_MEMBER)
    message(STATUS "mb: catedyn at ${CATEDYN_ROOT} has the observer's patch")
endif()

# Whether catenae's chain state names its chain, as over a copy with patch/chain_type.patch: reductions() is
# then deduced from a state alone (tests/test_reaching.cpp).
file(STRINGS "${CATENAE_ROOT}/include/catenae/chain.h" _mb_chain_type REGEX "using chain_type +=")
if(_mb_chain_type)
    target_compile_definitions(mb INTERFACE MB_STATE_NAMES_CHAIN)
    message(STATUS "mb: catenae at ${CATENAE_ROOT} has a chain state that names its chain")
endif()

function(_mb_part part target)
    if(NOT TARGET mb_part_${part})
        add_custom_target(mb_part_${part})
    endif()
    add_dependencies(mb_part_${part} ${target})
endfunction()

function(mb_add_tests part)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "TIMEOUT;EMULATED_TIMEOUT" "SOURCES")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_SOURCES)
        message(FATAL_ERROR "mb_add_tests(${part} SOURCES <src>... [TIMEOUT <s>] [EMULATED_TIMEOUT <s>])")
    endif()
    set(_limits)
    if(arg_TIMEOUT)
        list(APPEND _limits TIMEOUT ${arg_TIMEOUT})
    endif()
    if(arg_EMULATED_TIMEOUT)
        list(APPEND _limits EMULATED_TIMEOUT ${arg_EMULATED_TIMEOUT})
    endif()
    catenae_add_test_image(mb_${part}_tests SOURCES ${arg_SOURCES} LABELS ${part} TEST_PREFIX ${part}. NOT_ON_SITE
                           ${_limits})
    target_link_libraries(mb_${part}_tests PRIVATE mb mb_warnings)
    target_include_directories(mb_${part}_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(mb_${part}_tests SYSTEM PRIVATE "${MB_CATENAE_SKETCH}/holder")
    _mb_part(${part} mb_${part}_tests)
endfunction()

function(mb_add_program part name)
    cmake_parse_arguments(PARSE_ARGV 2 arg "RUN" "" "SOURCES;DEFINITIONS")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_SOURCES)
        message(FATAL_ERROR "mb_add_program(${part} ${name} SOURCES <src>... [DEFINITIONS <def>...] [RUN])")
    endif()
    add_executable(mb_${part}_${name} ${arg_SOURCES})
    target_compile_definitions(mb_${part}_${name} PRIVATE ${arg_DEFINITIONS})
    target_include_directories(mb_${part}_${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(mb_${part}_${name} SYSTEM PRIVATE "${MB_CATENAE_SKETCH}/holder")
    target_link_libraries(mb_${part}_${name} PRIVATE mb mb_warnings catenae::trap_handler catenae::contraction)
    _mb_part(${part} mb_${part}_${name})
    if(arg_RUN AND NOT CMAKE_CROSSCOMPILING)
        add_test(NAME ${part}.${name} COMMAND mb_${part}_${name})
        set_tests_properties(${part}.${name} PROPERTIES LABELS ${part})
    endif()
endfunction()

# Counted by catenae's scripts/icount.py under the prefix mb_icount_, so a workload prints the
# ratchet's DONE line and defines catenae_host_counted(), as catedyn's bench/icount/ rows do; a part's
# workloads are in <tree>/icount/<part>.
function(mb_add_workload part name)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "SOURCES;DEFINITIONS")
    if(arg_UNPARSED_ARGUMENTS OR NOT arg_SOURCES)
        message(FATAL_ERROR "mb_add_workload(${part} ${name} SOURCES <src>... [DEFINITIONS <def>...])")
    endif()
    add_executable(mb_icount_${name} ${arg_SOURCES})
    target_compile_definitions(mb_icount_${name} PRIVATE ${arg_DEFINITIONS})
    target_include_directories(mb_icount_${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CATENAE_ROOT}/tools/probe"
                                                         "${CATEDYN_ROOT}/bench/icount" "${CATEDYN_ROOT}/examples")
    target_link_libraries(mb_icount_${name} PRIVATE mb mb_warnings catenae::trap_handler)
    set_target_properties(mb_icount_${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/icount/${part}")
    if(NOT TARGET mb_rows_${part})
        add_custom_target(mb_rows_${part})
    endif()
    add_dependencies(mb_rows_${part} mb_icount_${name})
    _mb_part(${part} mb_icount_${name})
endfunction()

# The parts. MB_PARTS names the ones to configure, so one half written does not stop another's
# build; every directory beside this file that holds a CMakeLists.txt when it is empty.
set(MB_PARTS "" CACHE STRING "the parts to configure; every part there is when empty")
set(_mb_parts ${MB_PARTS})
if(NOT _mb_parts)
    file(GLOB _mb_files RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/*/CMakeLists.txt")
    foreach(_file IN LISTS _mb_files)
        get_filename_component(_part "${_file}" DIRECTORY)
        list(APPEND _mb_parts "${_part}")
    endforeach()
endif()
foreach(_part IN LISTS _mb_parts)
    add_subdirectory("${PROJECT_SOURCE_DIR}/${_part}" "${PROJECT_BINARY_DIR}/${_part}")
endforeach()
string(REPLACE ";" " " _mb_names "${_mb_parts}")
message(STATUS "mb: parts: ${_mb_names}")
