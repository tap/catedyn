# Copyright 2026 Timothy Place
#
# Throwaway: the broadcast chain's sketch (docs/design/broadcast.md), built over catedyn's tree and
# its bench, so that the sketch's rows and catedyn's are counted by one toolchain. README.md gives
# the commands.
cmake_minimum_required(VERSION 3.20)
project(broadcast_sketch LANGUAGES C CXX)

set(CATEDYN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CATEDYN_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CATEDYN_BUILD_CAPI OFF CACHE BOOL "" FORCE)
set(CATEDYN_BUILD_BENCH ON CACHE BOOL "" FORCE)
add_subdirectory(../../.. catedyn)

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(measure measure.cpp)
    target_include_directories(measure PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(measure PRIVATE catedyn catenae::trap_handler catenae::contraction)
endif()
