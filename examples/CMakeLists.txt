# Copyright 2026 Timothy Place
#
# The examples' programs, scripts/carry.py's output from catenae at the pin: the build compiles
# them and CTest runs them. An example passes when it exits 0 and prints its CATENAE_EXAMPLE_DONE
# line (the bare-metal legs judge the text, since semihosting does not reliably carry an exit code).
function(catedyn_add_example name)
    add_executable(catedyn_example_${name} ${name}.cpp)
    target_include_directories(catedyn_example_${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(catedyn_example_${name} PRIVATE catedyn catenae::trap_handler catenae::test_warnings)
    add_test(NAME example.${name} COMMAND catedyn_example_${name})
    set_tests_properties(example.${name} PROPERTIES PASS_REGULAR_EXPRESSION "CATENAE_EXAMPLE_DONE ok=1" TIMEOUT 120)
endfunction()

catedyn_add_example(dynamics)
catedyn_add_example(leveling)
catedyn_add_example(ducking)
