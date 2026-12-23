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

# The library's own language and flags for the sketch's programs (C++17, no exceptions, no RTTI).
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)

foreach(_kind IN ITEMS broadcast_f32:0 broadcast_q31:1 tp_limiter_f32:2 limiter_f32:3 tp_limiter_q31:4 limiter_q31:5
                       tp0_limiter_f32:6 tp0_limiter_q31:7 overhead_f32:8 overhead_q31:9 broadcast_q15:10 overhead_q15:11
                       upto_hp_f32:12 upto_agc_f32:13 upto_comp_f32:14 upto_hp_q31:15 upto_agc_q31:16 upto_comp_q31:17)
    string(REPLACE ":" ";" _parts "${_kind}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _id)
    add_executable(sketch_icount_${_name} count_main.cpp)
    target_compile_definitions(sketch_icount_${_name} PRIVATE SKETCH_KIND=${_id})
    target_include_directories(sketch_icount_${_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(sketch_icount_${_name} PRIVATE catedyn_bench_support catenae::trap_handler)
endforeach()

# What each stage does to the counted calls, the counts' own signal (count.sh prints it last).
if(NOT CMAKE_CROSSCOMPILING)
    foreach(_kind IN ITEMS f32:0 q31:1)
        string(REPLACE ":" ";" _parts "${_kind}")
        list(GET _parts 0 _name)
        list(GET _parts 1 _id)
        add_executable(count_report_${_name} count_main.cpp)
        target_compile_definitions(count_report_${_name} PRIVATE SKETCH_KIND=${_id} SKETCH_REPORT=1)
        target_include_directories(count_report_${_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(count_report_${_name} PRIVATE catedyn catenae::trap_handler catenae::contraction)
    endforeach()
endif()

if(NOT CMAKE_CROSSCOMPILING)
    add_executable(measure measure.cpp)
    target_include_directories(measure PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(measure PRIVATE catedyn catenae::trap_handler catenae::contraction)
endif()

# The lead's checks of the design's audit (docs/audits/2026-12-23-broadcast-design.md), over the sketch as audited (as_audited/).
if(NOT CMAKE_CROSSCOMPILING)
    find_package(Threads REQUIRED)
    add_executable(lead audit/lead.cpp)
    target_include_directories(lead PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lead PRIVATE catedyn catenae::trap_handler catenae::contraction Threads::Threads)
endif()

# The lead's checks of the second audit (docs/audits/2026-12-23-broadcast-design-second.md), over as_audited2/, the sketch as that audit read it.
if(NOT CMAKE_CROSSCOMPILING)
    add_executable(lead2 audit2/lead.cpp)
    target_include_directories(lead2 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(lead2 PRIVATE catedyn catenae::trap_handler catenae::contraction Threads::Threads)
endif()
