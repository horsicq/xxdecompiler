# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K101: real compiled 3.10-3.14 fixtures: 3.14 negated identity/membership decisions, while loops ending in an
# inverted exit decision, dead unpack stores and returns from unprotected for loops (compile only).
set(_k101_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k101_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k101_seen "")
foreach(_k101_python IN LISTS _k101_interpreters)
    execute_process(COMMAND "${_k101_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k101_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k101_tag MATCHES "^(310|311|312|313|314)$" AND NOT _k101_tag IN_LIST _k101_seen)
        list(APPEND _k101_seen "${_k101_tag}")
        add_test(NAME xxdecompiler_python_k101_${_k101_tag}
            COMMAND "${_k101_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k101.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k101-${_k101_tag}")
        set_tests_properties(xxdecompiler_python_k101_${_k101_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
