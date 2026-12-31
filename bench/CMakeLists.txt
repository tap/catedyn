# Copyright 2026 Timothy Place
#
# The ratchet's workloads of the dynamics, the gate and the chains (CATEDYN_BUILD_BENCH), one binary per
# scenario, catedyn_icount_<scenario>, in icount/ of the build. .github/workflows/bench.yml counts
# each on catenae's six keys with catenae's scripts/icount.py and gates it against
# bench/baselines.json, as catenae's ratchet gates its own rows.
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

function(catedyn_add_icount scenario source)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "DEFINITIONS")
    set(_target catedyn_icount_${scenario})
    add_executable(${_target} ${source})
    target_compile_definitions(${_target} PRIVATE ${arg_DEFINITIONS})
    target_link_libraries(${_target} PRIVATE catedyn_bench_support)
    set_target_properties(${_target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/icount")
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
        catedyn_add_icount(${_kname}_${_fname} icount/gate_main.cpp
                           DEFINITIONS CATEDYN_GATE_KIND=${_kid} CATEDYN_GATE_Q31=${_fq31})
    endforeach()
endforeach()
catedyn_add_icount(callmax_design_gate icount/gate_design_main.cpp)
catedyn_add_icount(callmax_design_q31_gate icount/gate_design_main.cpp DEFINITIONS CATEDYN_GATE_Q31=1)

# The broadcast chain at EBU R 128 and the limiter's true-peak form alone, in float and q31, and the
# sample-peak limiter in q31 beside them, on the design's counted signal; and what one
# broadcast_designer<S, 2>::from_spec() costs in each (QEMU keys only).
catedyn_add_icount(broadcast_f32 icount/broadcast_main.cpp DEFINITIONS CATEDYN_BROADCAST_KIND=0)
catedyn_add_icount(limiter_tp_f32 icount/broadcast_main.cpp DEFINITIONS CATEDYN_BROADCAST_KIND=1)
catedyn_add_icount(broadcast_q31 icount/broadcast_main.cpp DEFINITIONS CATEDYN_BROADCAST_KIND=2)
catedyn_add_icount(limiter_tp_q31 icount/broadcast_main.cpp DEFINITIONS CATEDYN_BROADCAST_KIND=3)
catedyn_add_icount(limiter_q31 icount/broadcast_main.cpp DEFINITIONS CATEDYN_BROADCAST_KIND=4)
catedyn_add_icount(callmax_design_broadcast icount/broadcast_design_main.cpp)
catedyn_add_icount(callmax_design_q31_broadcast icount/broadcast_design_main.cpp
                   DEFINITIONS CATEDYN_BROADCAST_DESIGN_Q31)
# The rows unwrap a design made at run time, which links the check's handler, as catenae's svf rows do;
# the designers' rows too, where Hexagon's clang keeps the chain's check out of line.
foreach(_row IN ITEMS broadcast_f32 limiter_tp_f32 broadcast_q31 limiter_tp_q31 limiter_q31 callmax_design_broadcast
                      callmax_design_q31_broadcast)
    target_link_libraries(catedyn_icount_${_row} PRIVATE catenae::trap_handler)
endforeach()

# The multiband compressor in float and q31, three bands and five, each chain a constant of
# examples/multiband_tables.h; and what one multiband_compressor_designer<S, 2, Bands>::from_spec()
# costs in each, the worst of ten (QEMU keys only).
catedyn_add_icount(multiband_3_f32 icount/multiband_main.cpp DEFINITIONS CATEDYN_MULTIBAND_BANDS=3)
catedyn_add_icount(multiband_5_f32 icount/multiband_main.cpp DEFINITIONS CATEDYN_MULTIBAND_BANDS=5)
catedyn_add_icount(multiband_3_q31 icount/multiband_main.cpp
                   DEFINITIONS CATEDYN_MULTIBAND_BANDS=3 CATEDYN_MULTIBAND_Q31=1)
catedyn_add_icount(multiband_5_q31 icount/multiband_main.cpp
                   DEFINITIONS CATEDYN_MULTIBAND_BANDS=5 CATEDYN_MULTIBAND_Q31=1)
catedyn_add_icount(callmax_design_multiband icount/multiband_design_main.cpp)
catedyn_add_icount(callmax_design_q31_multiband icount/multiband_design_main.cpp
                   DEFINITIONS CATEDYN_MULTIBAND_DESIGN_Q31)
# The designer unwraps the designs it makes, so its rows link the check's handler; the chains' rows link it
# too, where a compiler keeps the chain's checks out of line.
foreach(_row IN ITEMS multiband_3_f32 multiband_5_f32 multiband_3_q31 multiband_5_q31 callmax_design_multiband
                      callmax_design_q31_multiband)
    target_link_libraries(catedyn_icount_${_row} PRIVATE catenae::trap_handler)
endforeach()

# --- The size and stack probes -----------------------------------------------------------
# catedyn_probe_<set> (sizes, from its map) and catedyn_stack_<set> (the stack painted and bounded),
# built as catenae's are and measured by catenae's scripts/ceilings.py --root over this tree's
# workshop.toml, whose [ceilings.probes] names the sets and their calls; their roots are in
# catedyn_probe. Both libraries are compiled with the frames and the call graphs GCC writes, which
# the static worst path reads (bare-metal GCC only, as catenae's: clang has no -fcallgraph-info).
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(_catedyn_stack_info -fstack-usage -fcallgraph-info=su)
    target_compile_options(catedyn PRIVATE ${_catedyn_stack_info})
    target_compile_options(catenae PRIVATE ${_catedyn_stack_info})
endif()

function(catedyn_add_probe set source)
    set(_size catedyn_probe_${set})
    add_executable(${_size} ${source})
    target_compile_definitions(${_size} PRIVATE CATENAE_PROBE_STACK=0)
    target_link_libraries(${_size} PRIVATE catedyn_bench_support)
    target_link_options(${_size} PRIVATE "LINKER:-Map=$<TARGET_FILE:${_size}>.map")

    set(_stack catedyn_stack_${set})
    add_executable(${_stack} ${source})
    target_compile_definitions(${_stack} PRIVATE CATENAE_PROBE_STACK=1)
    target_compile_options(${_stack} PRIVATE ${_catedyn_stack_info})
    target_link_libraries(${_stack} PRIVATE catedyn_bench_support)
endfunction()

# The stages from tables in ROM, which the link-stage gate reads, and the designers.
catedyn_add_probe(dynamics probe/dynamics_probe.cpp)
catedyn_add_probe(dynamics_fixed probe/dynamics_fixed_probe.cpp)
catedyn_add_probe(agc probe/agc_probe.cpp)
catedyn_add_probe(agc_fixed probe/agc_fixed_probe.cpp)
catedyn_add_probe(gate probe/gate_probe.cpp)
catedyn_add_probe(broadcast probe/broadcast_probe.cpp)
catedyn_add_probe(multiband probe/multiband_probe.cpp)
catedyn_add_probe(multiband_fixed probe/multiband_fixed_probe.cpp)
catedyn_add_probe(designers probe/designers_probe.cpp)
catedyn_add_probe(designers_fixed probe/designers_fixed_probe.cpp)
# The multiband compressor's designer unwraps the designs it makes, so its probes link the check's handler.
foreach(_set IN ITEMS designers designers_fixed)
    target_link_libraries(catedyn_probe_${_set} PRIVATE catenae::trap_handler)
    target_link_libraries(catedyn_stack_${_set} PRIVATE catenae::trap_handler)
endforeach()

# --- The link-stage gate -----------------------------------------------------------------
# catenae's scripts/link_gate.py over each probe of a stage whose designs are tables: an image of
# the float profile, or of fixed point, that links a software-double or double-libm routine is
# refused. On the Arm legs alone, as catenae's: where the FPU has double precision (the M55) a double
# product is an instruction and no routine, which the gate cannot see. CTest runs them in the Bench
# job, -L link_gate.
if(CMAKE_SYSTEM_NAME STREQUAL "Generic" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    foreach(_gate IN ITEMS dynamics:Dynamics dynamics_fixed:DynamicsFixed agc:Agc agc_fixed:AgcFixed gate:Gate
                           broadcast:Broadcast multiband:Multiband multiband_fixed:MultibandFixed)
        string(REPLACE ":" ";" _parts "${_gate}")
        list(GET _parts 0 _set)
        list(GET _parts 1 _name)
        add_test(NAME link_gate.${_name}ImageHasNoSoftwareDouble
                 COMMAND ${Python3_EXECUTABLE} "${_catedyn_catenae_root}/scripts/link_gate.py"
                         $<TARGET_FILE:catedyn_probe_${_set}>)
    endforeach()
    # The gate's proof on this tree's own images: where double is software (the M4, the M4F, the
    # M33), the designers' probe, which makes its designs at run time, is refused.
    include(CheckCXXSourceCompiles)
    check_cxx_source_compiles("
#if !(defined(__ARM_FP) && (__ARM_FP & 8))
#error double is software here
#endif
int main() { return 0; }" CATEDYN_HARDWARE_DOUBLE)
    if(NOT CATEDYN_HARDWARE_DOUBLE)
        add_test(NAME link_gate.ADesignerMadeAtRunTimeLinksSoftwareDouble
                 COMMAND ${Python3_EXECUTABLE} "${_catedyn_catenae_root}/scripts/link_gate.py" --expect-refusal
                         $<TARGET_FILE:catedyn_probe_designers>)
    endif()
    # The second gate, no heap: neither compiled library and no probe's translation unit references
    # an allocator, read from the symbols each leaves undefined.
    set(_probe_objects)
    foreach(_set IN ITEMS dynamics dynamics_fixed agc agc_fixed gate multiband multiband_fixed designers
                          designers_fixed)
        list(APPEND _probe_objects $<TARGET_OBJECTS:catedyn_probe_${_set}>)
    endforeach()
    add_test(NAME link_gate.LibrariesAndProbesReferenceNoAllocator
             COMMAND ${Python3_EXECUTABLE} "${_catedyn_catenae_root}/scripts/link_gate.py" --allocators
                     --nm ${CMAKE_NM} $<TARGET_FILE:catedyn> $<TARGET_FILE:catenae> ${_probe_objects})
    get_property(_gate_tests DIRECTORY PROPERTY TESTS)
    list(FILTER _gate_tests INCLUDE REGEX "^link_gate[.]")
    set_tests_properties(${_gate_tests} PROPERTIES LABELS link_gate)
endif()
