# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K91: real compiled 3.10-3.14 fixtures: exit spellings, late folded constants, suspension None,
# borrowed-load layout (compile only).
set(_k91_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k91_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k91_seen "")
foreach(_k91_python IN LISTS _k91_interpreters)
    execute_process(COMMAND "${_k91_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k91_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k91_tag MATCHES "^(310|311|312|313|314)$" AND NOT _k91_tag IN_LIST _k91_seen)
        list(APPEND _k91_seen "${_k91_tag}")
        add_test(NAME xxdecompiler_python_k91_${_k91_tag}
            COMMAND "${_k91_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k91.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k91-${_k91_tag}")
        set_tests_properties(xxdecompiler_python_k91_${_k91_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
