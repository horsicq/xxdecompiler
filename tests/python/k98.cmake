# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K98: real compiled 3.10-3.14 fixtures: 3.14 large constant tables, chained comparisons, borrowed loads after
# copied exits, comprehension restores and try statements (compile only).
set(_k98_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k98_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k98_seen "")
foreach(_k98_python IN LISTS _k98_interpreters)
    execute_process(COMMAND "${_k98_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k98_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k98_tag MATCHES "^(310|311|312|313|314)$" AND NOT _k98_tag IN_LIST _k98_seen)
        list(APPEND _k98_seen "${_k98_tag}")
        add_test(NAME xxdecompiler_python_k98_${_k98_tag}
            COMMAND "${_k98_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k98.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k98-${_k98_tag}")
        set_tests_properties(xxdecompiler_python_k98_${_k98_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
