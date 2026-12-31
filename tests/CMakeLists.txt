# Copyright 2026 Timothy Place
#
# catedyn's battery, each image made by catenae_add_test_image() of catenae's
# cmake/catenae_testing.cmake: hosted, an image's tests are registered one by one; on the
# bare-metal legs each image is one CTest test judged on what it prints. What was carried from
# catenae is listed in NOTICE.md.

# The compressor, the limiter and the expander, their designs and their fixed point, as catenae's
# main image holds them; with what their readings say and the tables catedyn writes for itself.
catenae_add_test_image(catedyn_tests_dynamics
    SOURCES
        test_dynamics.cpp
        test_dynamics_design.cpp
        test_dynamics_fixed.cpp
        test_dynamics_floors.cpp
        test_dynamics_reading.cpp
        test_tables.cpp)
target_link_libraries(catedyn_tests_dynamics PRIVATE catedyn)
target_include_directories(catedyn_tests_dynamics PRIVATE ../examples)

# agc, the leveler: its equations, its design and its limits. An image of its own, as in catenae.
catenae_add_test_image(catedyn_tests_agc
    SOURCES
        test_agc.cpp
        test_agc_design.cpp
        test_agc_fixed.cpp)
target_link_libraries(catedyn_tests_agc PRIVATE catedyn)
target_include_directories(catedyn_tests_agc PRIVATE ../examples)

# What a dynamics stage takes its level of: the detect forms in compressor, expander and agc.
catenae_add_test_image(catedyn_tests_detect
    SOURCES
        test_detect.cpp
        test_keyed_dynamics.cpp)
target_link_libraries(catedyn_tests_detect PRIVATE catedyn)
target_include_directories(catedyn_tests_detect PRIVATE ../examples)

# The gate, catedyn's own: its reduction, the expander at no hysteresis, its designer, its forms,
# its limits and its reading, an image of its own as each stage's is. The rows' counted signal and
# design are the bench's and the examples'.
catenae_add_test_image(catedyn_tests_gate
    SOURCES
        test_gate.cpp
        test_gate_limits.cpp
        test_gate_reading.cpp)
target_link_libraries(catedyn_tests_gate PRIVATE catedyn)
target_include_directories(catedyn_tests_gate PRIVATE ../examples ../bench/icount)

# The broadcast chain: its designer, the limiter's true-peak form against its model, and the limits
# the design measured, on the signals tests/broadcast_signals.h holds and those its support makes.
catenae_add_test_image(catedyn_tests_broadcast
    SOURCES
        test_broadcast.cpp
        test_broadcast_fixed.cpp
        test_broadcast_limits.cpp)
target_link_libraries(catedyn_tests_broadcast PRIVATE catedyn)

# The multiband compressor: its type and its spec, its designer and tables, set_band() and
# reductions(), what is composed around it and in its bands, catenae's generic harness over its shapes, its
# limits, and the composition of two bands by hand that it is held to.
catenae_add_test_image(catedyn_tests_multiband
    SOURCES
        test_multiband.cpp
        test_multiband_band_chains.cpp
        test_multiband_chain.cpp
        test_multiband_compositions.cpp
        test_multiband_design.cpp
        test_multiband_generic.cpp
        test_multiband_generic_double.cpp
        test_multiband_limits.cpp
        test_multiband_moves.cpp
        test_multiband_reaching.cpp
        test_multiband_sizes.cpp
        test_multiband_two_bands.cpp)
target_link_libraries(catedyn_tests_multiband PRIVATE catedyn)
target_include_directories(catedyn_tests_multiband PRIVATE ../examples)

# The same in fixed point, an image of its own: with the floating-point one it would come near the M55's 2 MB of code.
catenae_add_test_image(catedyn_tests_multiband_fixed
    SOURCES
        test_multiband_fixed.cpp
        test_multiband_fixed_generic.cpp
        test_multiband_fixed_limits.cpp
        test_multiband_fixed_order_12.cpp
        test_multiband_fixed_order_12_moves.cpp
        test_multiband_fixed_order_12_room.cpp
        test_multiband_fixed_order_16.cpp
        test_multiband_fixed_order_16_moves.cpp
        test_multiband_fixed_order_16_room.cpp
        test_multiband_fixed_orders.cpp)
target_link_libraries(catedyn_tests_multiband_fixed PRIVATE catedyn)
target_include_directories(catedyn_tests_multiband_fixed PRIVATE ../examples)

# examples/multiband_tables.h and multiband_presets.h are two programs' outputs, compared where their
# double arithmetic and C library are the ones they were printed with, a hosted Linux on x86-64;
# test_multiband_design.cpp holds the tables to the designers on every leg.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$" AND NOT CMAKE_CROSSCOMPILING)
    foreach(_header IN ITEMS tables presets)
        add_executable(catedyn_print_multiband_${_header} print_multiband_${_header}.cpp)
        target_link_libraries(catedyn_print_multiband_${_header} PRIVATE catedyn catenae::trap_handler
                                                                         catenae::test_warnings catenae::contraction)
    endforeach()
    add_test(NAME tables.TheMultibandTablesAreThePrintersOutput
             COMMAND ${CMAKE_COMMAND} -DPRINTER=$<TARGET_FILE:catedyn_print_multiband_tables>
                     -DHEADER=${PROJECT_SOURCE_DIR}/examples/multiband_tables.h
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/compare_printed.cmake")
    add_test(NAME tables.TheMultibandPresetsAreThePrintersOutput
             COMMAND ${CMAKE_COMMAND} -DPRINTER=$<TARGET_FILE:catedyn_print_multiband_presets>
                     -DHEADER=${PROJECT_SOURCE_DIR}/examples/multiband_presets.h
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/compare_printed.cmake")
endif()

# What must not compile: the carried cases, over catedyn's own fixtures where a case takes a stage
# with a control, a key or a backing.
catenae_add_compile_fail_cases(catedyn DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail"
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" LINK_LIBRARIES catedyn)

# What must and must not link: the designers' object at each level, into a probe of the dynamics'
# designer, one of the gate's and one of the broadcast chain's at each level.
foreach(_level IN ITEMS boundary audit)
    add_library(catedyn_at_${_level} OBJECT EXCLUDE_FROM_ALL ../src/broadcast_design.cpp ../src/dynamics_design.cpp
                                                            ../src/gate_design.cpp)
    target_link_libraries(catedyn_at_${_level} PRIVATE catenae_link_headers_${_level} catedyn_headers
                                                       catenae::library_warnings catenae::no_exceptions
                                                       catenae::contraction)
endforeach()
foreach(_object IN ITEMS boundary audit)
    foreach(_image IN ITEMS boundary audit)
        set(_expect)
        if(NOT _object STREQUAL _image)
            # GNU ld, lld and ld64 print the demangled name, MSVC's linker the decorated one too.
            set(_expect EXPECT "catedyn::${_image}::detail::compressor_numbers_of|compressor_numbers_of@detail@${_image}@catedyn")
        endif()
        catenae_add_link_case(catedyn_link_${_object}_into_${_image}
                              SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/link/calls_designer.cpp" LEVEL ${_image}
                              LINK_LIBRARIES catedyn_headers catedyn_at_${_object} ${_expect}
                              NAME link.catedyn.${_object}_into_${_image})
        set(_expect)
        if(NOT _object STREQUAL _image)
            set(_expect EXPECT "catedyn::${_image}::detail::gate_numbers_of|gate_numbers_of@detail@${_image}@catedyn")
        endif()
        catenae_add_link_case(catedyn_link_gate_${_object}_into_${_image}
                              SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/link/calls_gate_designer.cpp" LEVEL ${_image}
                              LINK_LIBRARIES catedyn_headers catedyn_at_${_object} ${_expect}
                              NAME link.catedyn.gate_${_object}_into_${_image})
        set(_expect)
        if(NOT _object STREQUAL _image)
            set(_expect EXPECT "catedyn::${_image}::detail::broadcast_refused|broadcast_refused@detail@${_image}@catedyn")
        endif()
        catenae_add_link_case(catedyn_link_broadcast_${_object}_into_${_image}
                              SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/link/calls_broadcast_designer.cpp" LEVEL ${_image}
                              LINK_LIBRARIES catedyn_headers catedyn_at_${_object} ${_expect}
                              NAME link.catedyn.broadcast_${_object}_into_${_image})
    endforeach()
endforeach()
