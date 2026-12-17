# Copyright 2026 Timothy Place
#
# catedyn's battery, each image made by catenae_add_test_image() of catenae's
# cmake/catenae_testing.cmake: hosted, an image's tests are registered one by one; on the
# bare-metal legs each image is one CTest test judged on what it prints. The carried files are
# scripts/carry.py's output from catenae at the pin (NOTICE.md); the rest is catedyn's own.

# The compressor, the limiter and the expander, their designs and their fixed point, as catenae's
# main image holds them; with the composition of two bands and the tables catedyn writes for itself.
catenae_add_test_image(catedyn_tests_dynamics
    SOURCES
        test_dynamics.cpp
        test_dynamics_design.cpp
        test_dynamics_fixed.cpp
        test_multiband.cpp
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

# The gate, catedyn's own: its reduction, the expander at no hysteresis, its designer, its forms
# and its limits, an image of its own as each stage's is. The rows' counted signal and design are
# the bench's and the examples'.
catenae_add_test_image(catedyn_tests_gate
    SOURCES
        test_gate.cpp
        test_gate_limits.cpp)
target_link_libraries(catedyn_tests_gate PRIVATE catedyn)
target_include_directories(catedyn_tests_gate PRIVATE ../examples ../bench/icount)

# What must not compile: the carried cases, over catedyn's own fixtures where a case takes a stage
# with a control, a key or a backing.
catenae_add_compile_fail_cases(catedyn DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail"
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" LINK_LIBRARIES catedyn)

# What must and must not link: the designers' object at each level, into a probe of the dynamics'
# designer and one of the gate's at each level.
foreach(_level IN ITEMS boundary audit)
    add_library(catedyn_at_${_level} OBJECT EXCLUDE_FROM_ALL ../src/dynamics_design.cpp ../src/gate_design.cpp)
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
    endforeach()
endforeach()
