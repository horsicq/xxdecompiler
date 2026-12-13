# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K100: real compiled 3.10-3.13 fixtures: positive suites that end a for-loop body in protected 3.12/3.13 code
# (identity/membership tests and the uncovered latch copy), one-fact near misses (compile only).
set(_k100_seen "")
foreach(_k100_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k100_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k100_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k100_tag MATCHES "^(310|311|312|313)$" AND NOT _k100_tag IN_LIST _k100_seen)
        list(APPEND _k100_seen "${_k100_tag}")
        add_test(NAME xxdecompiler_python_k100_${_k100_tag}
            COMMAND "${_k100_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k100.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k100-${_k100_tag}")
        set_tests_properties(xxdecompiler_python_k100_${_k100_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
