# Copyright 2026 Timothy Place
#
# The behaviour and the Limits (README.md): a program a question, whose tables run.sh saves in out/,
# and the tests that pin what a card would say.

foreach(_program IN ITEMS curve gains ceiling dry bands motion moves steps bypass ends wide times tails fixed)
    mb_add_program(measure ${_program} SOURCES ${_program}.cpp)
endforeach()

# Its searches run beside each other on the host's threads.
if(NOT CMAKE_CROSSCOMPILING)
    mb_add_program(measure room SOURCES room.cpp)
endif()

mb_add_tests(measure SOURCES test_limits.cpp test_moves.cpp test_ends.cpp TIMEOUT 600 EMULATED_TIMEOUT 3600)

# A look-ahead that keys a gate inside a band, which is refused.
if(NOT CMAKE_CROSSCOMPILING)
    add_test(NAME measure.compile_fail
             COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/compile_fail.sh" "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(measure.compile_fail PROPERTIES LABELS measure
        ENVIRONMENT "CATENAE_ROOT=${CATENAE_ROOT};CATEDYN_ROOT=${CATEDYN_ROOT};GENERATED=${CMAKE_BINARY_DIR}/catedyn/catenae/generated/include")
endif()
