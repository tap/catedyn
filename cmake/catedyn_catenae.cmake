# Copyright 2026 Timothy Place
#
# catenae, which catedyn is written on, from a checkout at the commit catenae.pin names
# (catenae's docs/design/breakout.md, E26). No submodule and no FetchContent:
#
#   - a project that includes catedyn and already has catenae's target keeps its own, and nothing
#     else is looked for;
#   - otherwise the checkout is CATEDYN_CATENAE_ROOT, by default ../catenae beside this tree
#     (scripts/fetch_catenae.sh puts one there at the pin), added as a subdirectory with its test
#     support where catedyn builds its battery;
#   - configure stops when the checkout is not at the pin, unless CATEDYN_CHECK_PIN is off (for
#     work on both trees at once, and the nightly against catenae's main).
#
# catenae's own options pass through as they are: CATENAE_CHECKS, CATENAE_FLUSH_TO_ZERO, the FFT
# back ends and the cross toolchains (cmake/ and platform/ of the checkout).

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../catenae.pin" _catedyn_pin LIMIT_COUNT 1)
set(CATEDYN_CATENAE_PIN "${_catedyn_pin}" CACHE INTERNAL "the commit of catenae catedyn is carried from")

if(TARGET catenae::catenae)
    message(STATUS "catedyn: catenae is the including project's")
    return()
endif()

set(CATEDYN_CATENAE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../catenae" CACHE PATH
    "the catenae checkout catedyn is built on (scripts/fetch_catenae.sh makes one at the pin)")
option(CATEDYN_CHECK_PIN "Stop at configure when the catenae checkout is not at catenae.pin" ON)
get_filename_component(CATEDYN_CATENAE_ROOT "${CATEDYN_CATENAE_ROOT}" ABSOLUTE)
if(NOT EXISTS "${CATEDYN_CATENAE_ROOT}/include/catenae/stage.h")
    message(FATAL_ERROR "catedyn: no catenae checkout at '${CATEDYN_CATENAE_ROOT}': run scripts/fetch_catenae.sh, "
                        "or name one with -DCATEDYN_CATENAE_ROOT=DIR")
endif()

find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CATEDYN_CATENAE_ROOT}" rev-parse HEAD
                    OUTPUT_VARIABLE _catedyn_at OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _catedyn_git)
endif()
if(NOT _catedyn_git EQUAL 0)
    set(_catedyn_at "unknown (not a git checkout)")
endif()
if(NOT _catedyn_at STREQUAL CATEDYN_CATENAE_PIN)
    if(CATEDYN_CHECK_PIN)
        message(FATAL_ERROR "catedyn: catenae at '${CATEDYN_CATENAE_ROOT}' is at ${_catedyn_at}, not at the pin "
                            "${CATEDYN_CATENAE_PIN} (catenae.pin). Check it out there (scripts/fetch_catenae.sh), "
                            "or configure with -DCATEDYN_CHECK_PIN=OFF to build on it as it is.")
    endif()
    message(WARNING "catedyn: catenae is at ${_catedyn_at}, not at the pin ${CATEDYN_CATENAE_PIN}: CATEDYN_CHECK_PIN is off")
else()
    message(STATUS "catedyn: catenae at the pin, ${CATEDYN_CATENAE_PIN}")
endif()

# catenae's test support where catedyn's battery is built, and its warnings as errors, as catedyn
# holds itself to them.
if(CATEDYN_BUILD_TESTS)
    set(CATENAE_TEST_SUPPORT ON CACHE BOOL "" FORCE)
endif()
set(CATENAE_WERROR ON CACHE BOOL "" FORCE)
add_subdirectory("${CATEDYN_CATENAE_ROOT}" catenae)
