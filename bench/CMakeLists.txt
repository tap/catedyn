# Copyright 2026 Timothy Place
#
# The ratchet's workloads of the dynamics (CATEDYN_BUILD_BENCH), one binary per scenario,
# catedyn_icount_<scenario>, in two directories of the build. carried/ holds the rows whose sources
# are scripts/carry.py's output from catenae's bench/icount/ at the pin; own/ holds catedyn's own,
# the gate's, which catenae has no row of. Each carried scenario is a row of catenae's ratchet under
# the same name and definitions, so .github/workflows/bench.yml counts catenae's row and catedyn's in
# one job with one toolchain and compares them exactly (catenae's scripts/icount.py --report-only
# --record, then --compare-json): the same cost, or a finding. Their names are written to
# icount_scenarios.txt, from which that job builds catenae's rows of the same names. The same job
# gates the own rows against bench/baselines.json.
if(CATENAE_CHECKS STREQUAL "audit")
    message(FATAL_ERROR "catedyn's bench is built at boundary only, as catenae's is: its counts are the shipping level's")
endif()

# catenae's probe header, the call markers the callmax_ rows are counted between, from the checkout
# that holds catenae's target.
get_target_property(_catedyn_catenae_root catenae SOURCE_DIR)

add_library(catedyn_bench_support INTERFACE)
target_include_directories(catedyn_bench_support INTERFACE "${_catedyn_catenae_root}/tools/probe"
                                                           "${PROJECT_SOURCE_DIR}/examples")
target_link_libraries(catedyn_bench_support INTERFACE catedyn catenae::test_warnings)

set(_catedyn_scenarios)
function(catedyn_add_icount scenario source)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "DEFINITIONS")
    set(_target catedyn_icount_${scenario})
    add_executable(${_target} ${source})
    target_compile_definitions(${_target} PRIVATE ${arg_DEFINITIONS})
    target_link_libraries(${_target} PRIVATE catedyn_bench_support)
    set_target_properties(${_target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/carried")
    set(_catedyn_scenarios ${_catedyn_scenarios} ${scenario} PARENT_SCOPE)
endfunction()

# catedyn's own rows: built into own/, gated by bench.yml against bench/baselines.json, and not
# written to icount_scenarios.txt, so no row of catenae's is built or compared for them.
function(catedyn_add_own_icount scenario source)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "DEFINITIONS")
    set(_target catedyn_icount_${scenario})
    add_executable(${_target} ${source})
    target_compile_definitions(${_target} PRIVATE ${arg_DEFINITIONS})
    target_link_libraries(${_target} PRIVATE catedyn_bench_support)
    set_target_properties(${_target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/own")
endfunction()

# Each stage of examples/dynamics_tables.h alone and the strip, in float; the de-esser in float and
# q31; the keyed stages in float, q31 and q15, and the strip with its compressor keyed.
foreach(_kind IN ITEMS compressor_f32:0 expander_f32:1 limiter_f32:2 dynamics:3 dynamics_q31:4 deesser_f32:5
                       deesser_q31:6 compressor_key1_f32:7 compressor_key2_f32:8 expander_key1_f32:9
                       compressor_key1_q31:10 compressor_key2_q31:11 expander_q31:12 expander_key1_q31:13
                       compressor_key1_q15:14 dynamics_keyed:15)
    string(REPLACE ":" ";" _parts "${_kind}")
    list(GET _parts 0 _kname)
    list(GET _parts 1 _kid)
    catedyn_add_icount(${_kname} icount/dynamics_main.cpp DEFINITIONS CATENAE_DYNAMICS_KIND=${_kid})
endforeach()
# What one dynamics from_spec() costs, the worst single call, in float and q31 (QEMU keys only).
foreach(_design IN ITEMS compressor:0 limiter:1 expander:2 agc:3)
    string(REPLACE ":" ";" _parts "${_design}")
    list(GET _parts 0 _dname)
    list(GET _parts 1 _did)
    catedyn_add_icount(callmax_design_${_dname} icount/dynamics_design_main.cpp
                       DEFINITIONS CATENAE_DYNAMICS_DESIGN=${_did})
    catedyn_add_icount(callmax_design_q31_${_dname} icount/dynamics_design_main.cpp
                       DEFINITIONS CATENAE_DYNAMICS_DESIGN=${_did} CATENAE_DYNAMICS_T=catenae::q31)
endforeach()
# The leveler: unweighted and K-weighted in float, the microphone's in q31, and keyed by a mono key.
foreach(_kind IN ITEMS agc_f32:0 agc_k_f32:1 agc_q31:2 agc_key1_f32:3 agc_key1_q31:4)
    string(REPLACE ":" ";" _parts "${_kind}")
    list(GET _parts 0 _kname)
    list(GET _parts 1 _kid)
    catedyn_add_icount(${_kname} icount/agc_main.cpp DEFINITIONS CATENAE_AGC_KIND=${_kid})
endforeach()

# The gate beside the expander of its numbers on the gate's own signal, in float and q31; and what
# one gate_design<float>::from_spec() and one gate_design<q31>::from_spec() cost (QEMU keys only).
foreach(_format IN ITEMS f32:0 q31:1)
    string(REPLACE ":" ";" _fparts "${_format}")
    list(GET _fparts 0 _fname)
    list(GET _fparts 1 _fq31)
    foreach(_kind IN ITEMS gate:0 gate_key1:1 closed_gate:2 hard_expander:3 hard_expander_key1:4
                           closed_hard_expander:5)
        string(REPLACE ":" ";" _parts "${_kind}")
        list(GET _parts 0 _kname)
        list(GET _parts 1 _kid)
        catedyn_add_own_icount(${_kname}_${_fname} icount/gate_main.cpp
                               DEFINITIONS CATEDYN_GATE_KIND=${_kid} CATEDYN_GATE_Q31=${_fq31})
    endforeach()
endforeach()
catedyn_add_own_icount(callmax_design_gate icount/gate_design_main.cpp)
catedyn_add_own_icount(callmax_design_q31_gate icount/gate_design_main.cpp DEFINITIONS CATEDYN_GATE_Q31=1)

list(JOIN _catedyn_scenarios "\n" _catedyn_scenario_lines)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/icount_scenarios.txt" "${_catedyn_scenario_lines}\n")
