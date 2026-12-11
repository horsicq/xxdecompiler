# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K94: real compiled 3.10-3.14 fixtures: 3.14 loops around try suites, borrowed loads after try
# suites, generator expression line layout (compile only).
set(_k94_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k94_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k94_seen "")
foreach(_k94_python IN LISTS _k94_interpreters)
    execute_process(COMMAND "${_k94_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k94_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k94_tag MATCHES "^(310|311|312|313|314)$" AND NOT _k94_tag IN_LIST _k94_seen)
        list(APPEND _k94_seen "${_k94_tag}")
        add_test(NAME xxdecompiler_python_k94_${_k94_tag}
            COMMAND "${_k94_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k94.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k94-${_k94_tag}")
        set_tests_properties(xxdecompiler_python_k94_${_k94_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
