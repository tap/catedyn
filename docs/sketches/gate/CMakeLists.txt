# Copyright 2026 Timothy Place
#
# Throwaway: the gate's sketch (docs/design/gate.md), built over catedyn's tree and its bench, so
# that the expander's rows and the sketch's are counted by one toolchain. README.md gives the
# commands.
cmake_minimum_required(VERSION 3.20)
project(gate_sketch LANGUAGES C CXX)

set(CATEDYN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CATEDYN_BUILD_BENCH ON CACHE BOOL "" FORCE)
add_subdirectory(../../.. catedyn)

foreach(_kind IN ITEMS gate_f32:0 gate0_f32:1 hard_expander_f32:2 gate_q31:3 gate0_q31:4 hard_expander_q31:5
                       gate_key1_f32:6 hard_expander_key1_f32:7 gate_key1_q31:8 hard_expander_key1_q31:9
                       closed_gate_f32:10 closed_hard_expander_f32:11 closed_gate_q31:12 closed_hard_expander_q31:13
                       overhead_f32:14 overhead_q31:15)
    string(REPLACE ":" ";" _parts "${_kind}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _id)
    add_executable(sketch_icount_${_name} count_main.cpp)
    target_compile_definitions(sketch_icount_${_name} PRIVATE SKETCH_KIND=${_id})
    target_include_directories(sketch_icount_${_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(sketch_icount_${_name} PRIVATE catedyn_bench_support)
endforeach()

# The equivalence on a key (G14): contraction off, as the battery is built, and the bench's flags.
add_executable(sketch_equal equal_main.cpp)
add_executable(sketch_equal_fused equal_main.cpp)
target_link_libraries(sketch_equal PRIVATE catenae::contraction)
foreach(_program IN ITEMS sketch_equal sketch_equal_fused)
    target_include_directories(${_program} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(${_program} PRIVATE catedyn_bench_support catenae::trap_handler)
endforeach()

add_executable(lead_fma audit/fma_main.cpp)
add_executable(lead_fma_nocontract audit/fma_main.cpp)
target_compile_options(lead_fma_nocontract PRIVATE -ffp-contract=off)
foreach(_program IN ITEMS lead_fma lead_fma_nocontract)
    target_include_directories(${_program} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/audit)
    target_link_libraries(${_program} PRIVATE catedyn_bench_support)
endforeach()

if(NOT CMAKE_CROSSCOMPILING)
    foreach(_program IN ITEMS tables measure)
        add_executable(${_program} ${_program}.cpp)
        target_link_libraries(${_program} PRIVATE catedyn catenae::trap_handler)
    endforeach()
    add_executable(lead audit/lead.cpp)
    target_include_directories(lead PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/audit)
    target_link_libraries(lead PRIVATE catedyn catenae::trap_handler)
endif()
