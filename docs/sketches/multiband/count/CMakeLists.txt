# Copyright 2026 Timothy Place
#
# Throwaway (docs/sketches/multiband, part "count"): the counted rows, in a Release tree and again in a
# MinSizeRel one, and in the second the code images and the probes, as catedyn's bench is built; run.sh asks
# for each. README.md names them.

set(_small OFF)
if(CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    set(_small ON)
endif()

# mb_count_row(NAME WHAT [LEVEL l] [BANDS b] [ORDER o] [CH c] [FRAMES f] [FORMAT f] [FORM f] [KIND k] [DOES d]
#              [ONE_LOOP])
#   what rows_main.cpp runs; its defaults are here. ONE_LOOP builds catenae's crossover with one resting loop.
function(mb_count_row name what)
    cmake_parse_arguments(PARSE_ARGV 2 arg "ONE_LOOP" "LEVEL;BANDS;ORDER;CH;FRAMES;FORMAT;FORM;KIND;DOES" "")
    set(_definitions MB_WHAT=MB_${what})
    if(arg_ONE_LOOP)
        list(APPEND _definitions MB_ONE_LOOP)
    endif()
    foreach(_pair IN ITEMS LEVEL:LOUD BANDS:3 ORDER:4 CH:2 FRAMES:64 FORMAT:F32 FORM:STEPS KIND:0 DOES:NOTHING)
        string(REPLACE ":" ";" _parts "${_pair}")
        list(GET _parts 0 _key)
        list(GET _parts 1 _default)
        if(DEFINED arg_${_key})
            set(_default "${arg_${_key}}")
        endif()
        if(_key MATCHES "^(LEVEL|FORMAT|FORM|DOES)$")
            set(_default "MB_${_default}")
        endif()
        list(APPEND _definitions MB_${_key}=${_default})
    endforeach()
    mb_add_workload(count ${name} SOURCES rows_main.cpp DEFINITIONS ${_definitions})
endfunction()

# --- The rows ----------------------------------------------------------------------------------------
# What a row's own loop costs: its input made, and two values folded.
foreach(_level IN ITEMS loud quiet silent knee above)
    string(TOUPPER ${_level} _LEVEL)
    mb_count_row(harness_${_level} HARNESS LEVEL ${_LEVEL})
    # The compressor alone, in each of its gain computer's branches.
    mb_count_row(comp_${_level} COMPRESSOR LEVEL ${_LEVEL})
endforeach()
mb_count_row(harness_mono HARNESS CH 1)
mb_count_row(harness_n1 HARNESS FRAMES 1)
mb_count_row(harness_mono_n1 HARNESS CH 1 FRAMES 1)
mb_count_row(comp_mono COMPRESSOR CH 1)
mb_count_row(comp_n1 COMPRESSOR FRAMES 1)
mb_count_row(comp_const COMPRESSOR FORM CONST)

# With no make-up, where a gain at rest is 1, and every band bypassed: the compressor alone, then the
# chain, a bypass also as a constant that the compiler sees.
foreach(_what IN ITEMS comp:COMPRESSOR:3 mb3:MULTIBAND:3 mb5:MULTIBAND:5)
    string(REPLACE ":" ";" _parts "${_what}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _row)
    list(GET _parts 2 _bands)
    mb_count_row(${_name}_unity_loud ${_row} BANDS ${_bands} KIND 1)
    mb_count_row(${_name}_unity_quiet ${_row} BANDS ${_bands} KIND 1 LEVEL QUIET)
    mb_count_row(${_name}_bypass ${_row} BANDS ${_bands} KIND 2)
    mb_count_row(${_name}_bypass_const ${_row} BANDS ${_bands} KIND 2 FORM CONST)
endforeach()

# The chain, the static form, 3 and 5 bands: every band compressing, and every band at rest.
foreach(_bands IN ITEMS 3 5)
    foreach(_level IN ITEMS loud quiet)
        string(TOUPPER ${_level} _LEVEL)
        mb_count_row(mb${_bands}_${_level} MULTIBAND BANDS ${_bands} LEVEL ${_LEVEL})
        mb_count_row(sum${_bands}_${_level} SPLIT_SUM BANDS ${_bands} LEVEL ${_LEVEL})
    endforeach()
    mb_count_row(mb${_bands}_const MULTIBAND BANDS ${_bands} FORM CONST)
    mb_count_row(sum${_bands}_const SPLIT_SUM BANDS ${_bands} FORM CONST)
    # The two again with no product and sum fused, where the constant must be the hidden one's bits.
    foreach(_form IN ITEMS steps const)
        string(TOUPPER ${_form} _FORM)
        mb_count_row(mb${_bands}_${_form}_nofuse MULTIBAND BANDS ${_bands} FORM ${_FORM})
        target_link_libraries(mb_icount_mb${_bands}_${_form}_nofuse PRIVATE catenae::contraction)
    endforeach()
    mb_count_row(mb${_bands}_ramps_rest MULTIBAND BANDS ${_bands} FORM RAMPS)
    mb_count_row(mb${_bands}_mono MULTIBAND BANDS ${_bands} CH 1)
    mb_count_row(mb${_bands}_mono_ramps_rest MULTIBAND BANDS ${_bands} CH 1 FORM RAMPS)
    mb_count_row(sum${_bands}_mono SPLIT_SUM BANDS ${_bands} CH 1)
endforeach()
mb_count_row(mb3_silent MULTIBAND LEVEL SILENT)
mb_count_row(mb3_o8_loud MULTIBAND ORDER 8)
mb_count_row(mb3_o8_quiet MULTIBAND ORDER 8 LEVEL QUIET)
mb_count_row(mb3_o8_ramps_rest MULTIBAND ORDER 8 FORM RAMPS)
mb_count_row(sum3_o8_loud SPLIT_SUM ORDER 8)
mb_count_row(mb3_n1 MULTIBAND FRAMES 1)
mb_count_row(mb3_n1_ramps_rest MULTIBAND FRAMES 1 FORM RAMPS)
mb_count_row(mb3_mono_n1 MULTIBAND CH 1 FRAMES 1)
mb_count_row(mb3_mono_n1_ramps_rest MULTIBAND CH 1 FRAMES 1 FORM RAMPS)
mb_count_row(sum3_n1 SPLIT_SUM FRAMES 1)

# What a host does to the bands around a call: one band's design set, by a place in the code and by a
# number, and every band's reduction read, by reductions() and by the hops written out. And the same where each
# band is a chain, compressor | gain, whose level is set too, both ways; that chain's own cost before them.
foreach(_bands IN ITEMS 3 5)
    foreach(_does IN ITEMS place number read hops)
        string(TOUPPER ${_does} _DOES)
        mb_count_row(mb${_bands}_${_does} MULTIBAND BANDS ${_bands} DOES ${_DOES})
        mb_count_row(mb${_bands}_gain_${_does} LEVELED BANDS ${_bands} DOES ${_DOES})
    endforeach()
    mb_count_row(mb${_bands}_gain_loud LEVELED BANDS ${_bands})
    mb_count_row(mb${_bands}_gain_quiet LEVELED BANDS ${_bands} LEVEL QUIET)
    mb_count_row(mb${_bands}_gain_const LEVELED BANDS ${_bands} FORM CONST)
    mb_count_row(mb${_bands}_gain_mute_place LEVELED BANDS ${_bands} DOES MUTE_PLACE)
    mb_count_row(mb${_bands}_gain_mute_number LEVELED BANDS ${_bands} DOES MUTE_NUMBER)
endforeach()

# The crossover's resting loop one function of both forms, as catenae's sketch had it before MB42's
# answer, against a function of each form, as it is: what moved in the rows above since, and by what.
foreach(_pair IN ITEMS mb3:3:4 mb5:5:4 mb3_o8:3:8)
    string(REPLACE ":" ";" _parts "${_pair}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _bands)
    list(GET _parts 2 _order)
    mb_count_row(${_name}_loud_one MULTIBAND BANDS ${_bands} ORDER ${_order} ONE_LOOP)
    mb_count_row(${_name}_ramps_rest_one MULTIBAND BANDS ${_bands} ORDER ${_order} FORM RAMPS ONE_LOOP)
endforeach()
mb_count_row(mb3_const_one MULTIBAND FORM CONST ONE_LOOP)
mb_count_row(mb5_const_one MULTIBAND BANDS 5 FORM CONST ONE_LOOP)
mb_count_row(mb3_n1_one MULTIBAND FRAMES 1 ONE_LOOP)
mb_count_row(mb3_n1_ramps_rest_one MULTIBAND FRAMES 1 FORM RAMPS ONE_LOOP)

# catedyn's own rows from its own sources, against bench/baselines.json: that this toolchain and this
# build count as the Bench job's do.
foreach(_pair IN ITEMS compressor_f32:0 dynamics:3 compressor_key1_q31:10)
    string(REPLACE ":" ";" _parts "${_pair}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _kind)
    mb_add_workload(count catedyn_${_name} SOURCES "${CATEDYN_ROOT}/bench/icount/dynamics_main.cpp"
                    DEFINITIONS CATENAE_DYNAMICS_KIND=${_kind})
endforeach()
if(CMAKE_CROSSCOMPILING)
    mb_add_workload(count callmax_catedyn_design_compressor
                    SOURCES "${CATEDYN_ROOT}/bench/icount/dynamics_design_main.cpp")
endif()

# catenae's sketch's row mb_comp_steps_b3, made here: its crossovers and its compressor.
mb_count_row(agree3 AGREE)

# Fixed point: the compressor alone, the two converts, and the holder of Q4.27 compressors over
# a frame of every band. Its crossover and band sum are not written.
foreach(_format IN ITEMS q31 q427)
    string(TOUPPER ${_format} _FORMAT)
    foreach(_level IN ITEMS loud quiet)
        string(TOUPPER ${_level} _LEVEL)
        mb_count_row(harness_${_format}_${_level} HARNESS FORMAT ${_FORMAT} LEVEL ${_LEVEL})
        mb_count_row(comp_${_format}_${_level} COMPRESSOR FORMAT ${_FORMAT} LEVEL ${_LEVEL})
    endforeach()
endforeach()
mb_count_row(converts_q31 CONVERTS FORMAT Q31)
foreach(_pair IN ITEMS 3:6 5:10)
    string(REPLACE ":" ";" _parts "${_pair}")
    list(GET _parts 0 _bands)
    list(GET _parts 1 _values)
    mb_count_row(harness_q427_c${_values} HARNESS FORMAT Q427 CH ${_values})
    mb_count_row(holder${_bands}_q427 HOLDER FORMAT Q427 BANDS ${_bands})
    mb_count_row(holder${_bands}_q427_read HOLDER FORMAT Q427 BANDS ${_bands} DOES READ)
    mb_count_row(holder${_bands}_q427_twice HOLDER FORMAT Q427 BANDS ${_bands} DOES TWICE)
endforeach()

# What a design costs: under QEMU the worst of the specs by the call markers; on the host, where
# icount.py counts no callmax_ row, a binary a spec whose counted region is the one call.
foreach(_pair IN ITEMS mb3:CHAIN:3:4 mb5:CHAIN:5:4 mb3_o8:CHAIN:3:8 split3:CROSSOVER:3:4 split5:CROSSOVER:5:4
                       split3_o8:CROSSOVER:3:8 band:BAND:3:4)
    string(REPLACE ":" ";" _parts "${_pair}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _what)
    list(GET _parts 2 _bands)
    list(GET _parts 3 _order)
    set(_definitions MB_DESIGN=MB_${_what} MB_BANDS=${_bands} MB_ORDER=${_order})
    if(CMAKE_CROSSCOMPILING)
        mb_add_workload(count callmax_design_${_name} SOURCES design_main.cpp DEFINITIONS ${_definitions})
    else()
        foreach(_spec IN ITEMS 0 1 2 3 4)
            mb_add_workload(count design_${_name}_s${_spec} SOURCES design_main.cpp
                            DEFINITIONS ${_definitions} MB_SPEC=${_spec})
        endforeach()
    endif()
endforeach()

mb_add_program(count sizes SOURCES sizes_main.cpp)

if(NOT CMAKE_CROSSCOMPILING)
    mb_count_row(harness_f64 HARNESS FORMAT F64)
    mb_count_row(mb3_f64 MULTIBAND FORMAT F64)
    mb_count_row(sum3_f64 SPLIT_SUM FORMAT F64)
    mb_count_row(comp_f64 COMPRESSOR FORMAT F64)
    mb_add_program(count tables SOURCES tables_main.cpp)
    mb_add_program(count report SOURCES report_main.cpp)
endif()

# --- The code images --------------------------------------------------------------------------------
if(NOT _small OR NOT CMAKE_CROSSCOMPILING)
    return()
endif()
# An image a stage, at the compiler's default contraction, linked as a caller's is: what its code
# weighs over the image that holds none, and what the link-stage gate reads.
function(mb_count_image name)
    add_executable(mb_image_${name} code_main.cpp)
    target_compile_definitions(mb_image_${name} PRIVATE ${ARGN})
    target_link_libraries(mb_image_${name} PRIVATE mb mb_warnings catenae::trap_handler)
    set_target_properties(mb_image_${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/images")
    _mb_part(count mb_image_${name})
endfunction()
mb_count_image(none MB_IMAGE=MB_NONE)
mb_count_image(comp_table MB_IMAGE=MB_COMP_TABLE)
mb_count_image(comp_spec MB_IMAGE=MB_COMP_SPEC)
foreach(_bands IN ITEMS 3 5)
    mb_count_image(sum${_bands}_table MB_IMAGE=MB_SUM_TABLE MB_BANDS=${_bands})
    mb_count_image(mb${_bands}_table MB_IMAGE=MB_MB_TABLE MB_BANDS=${_bands})
    mb_count_image(mb${_bands}_spec MB_IMAGE=MB_MB_SPEC MB_BANDS=${_bands})
    mb_count_image(mb${_bands}_ramps_table MB_IMAGE=MB_MB_TABLE MB_BANDS=${_bands} MB_RAMPS=1)
    mb_count_image(mb${_bands}_ramps_spec MB_IMAGE=MB_MB_SPEC MB_BANDS=${_bands} MB_RAMPS=1)
    # A chain a host holds in a variable, and what reaching its bands adds to that image.
    foreach(_does IN ITEMS nothing place number read)
        string(TOUPPER ${_does} _DOES)
        mb_count_image(mb${_bands}_held_${_does} MB_IMAGE=MB_MB_HELD MB_BANDS=${_bands} MB_DOES=MB_${_DOES})
        mb_count_image(mb${_bands}_gain_held_${_does} MB_IMAGE=MB_MB_HELD MB_BANDS=${_bands} MB_DOES=MB_${_DOES} MB_LEVELS=1)
    endforeach()
    mb_count_image(mb${_bands}_gain_table MB_IMAGE=MB_MB_TABLE MB_BANDS=${_bands} MB_LEVELS=1)
endforeach()

# --- The size and stack probes ----------------------------------------------------------------------
# mb_probe_<set> and mb_stack_<set>, made as catedyn's bench makes its own and measured by catenae's
# scripts/ceilings.py over probes.toml, whose sets and calls these are. The three compiled libraries are
# built with the frames and the call graphs GCC writes, which move no code.
set(_stack_info -fstack-usage -fcallgraph-info=su)
foreach(_library IN ITEMS catenae catedyn catenae_sketch)
    target_compile_options(${_library} PRIVATE ${_stack_info})
endforeach()
foreach(_set multiband moving bands designers)
    string(TOUPPER ${_set} _SET)
    foreach(_kind IN ITEMS probe:0 stack:1)
        string(REPLACE ":" ";" _parts "${_kind}")
        list(GET _parts 0 _name)
        list(GET _parts 1 _stack)
        set(_image mb_${_name}_${_set})
        add_executable(${_image} probe_main.cpp)
        # The paint is deep enough for the designers' calls.
        target_compile_definitions(${_image} PRIVATE MB_PROBE_${_SET}=1 CATENAE_PROBE_STACK=${_stack}
                                                     CATENAE_PROBE_PAINT_BYTES=16384)
        target_include_directories(${_image} PRIVATE "${CATENAE_ROOT}/tools/probe")
        target_link_libraries(${_image} PRIVATE mb mb_warnings catenae::trap_handler)
        _mb_part(count ${_image})
    endforeach()
    target_link_options(mb_probe_${_set} PRIVATE "LINKER:-Map=$<TARGET_FILE:mb_probe_${_set}>.map")
    target_compile_options(mb_stack_${_set} PRIVATE ${_stack_info})
endforeach()
