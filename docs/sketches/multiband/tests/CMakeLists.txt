# Copyright 2026 Timothy Place
#
# The type, the spec, the designer and the observer, tested (../README.md).

mb_add_tests(tests
    SOURCES test_generic_float.cpp test_generic_double.cpp test_chain.cpp test_design.cpp test_reaching.cpp
            test_two_bands.cpp test_observer.cpp test_sizes.cpp
    TIMEOUT 600 EMULATED_TIMEOUT 3600)

# What writes three_bands_tables.h (../README.md).
mb_add_program(tests tables SOURCES print_tables.cpp)

# What does not compile, with what it says: g++ and clang++ each, whatever this tree's compiler is.
if(NOT CMAKE_CROSSCOMPILING)
    add_test(NAME tests.compile_fail COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail.sh" "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(tests.compile_fail PROPERTIES LABELS tests
        ENVIRONMENT "CATENAE_ROOT=${CATENAE_ROOT};CATEDYN_ROOT=${CATEDYN_ROOT};GENERATED=${CMAKE_BINARY_DIR}/catedyn/catenae/generated/include")
endif()
