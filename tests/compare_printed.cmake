# Copyright 2026 Timothy Place
#
# cmake -DPRINTER=... -DHEADER=... -P compare_printed.cmake: runs PRINTER and fails where HEADER is not,
# byte for byte, what it prints.
execute_process(COMMAND "${PRINTER}" OUTPUT_VARIABLE _printed RESULT_VARIABLE _result)
if(NOT _result EQUAL 0)
    message(FATAL_ERROR "${PRINTER} failed: ${_result}")
endif()
file(READ "${HEADER}" _header)
if(NOT _printed STREQUAL _header)
    message(FATAL_ERROR "${HEADER} is not what ${PRINTER} prints: where the numbers were meant to move, "
                        "write its output there")
endif()
