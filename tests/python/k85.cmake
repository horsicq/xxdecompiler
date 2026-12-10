# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K85: jumps aimed at a loop header or a loop latch; one-fact refusals of F1's
# inherited jump rows (3.6-3.14, compile only).
set(_k85_interpreters ${XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS} ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k85_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k85_seen "")
foreach(_k85_python IN LISTS _k85_interpreters)
    execute_process(COMMAND "${_k85_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k85_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k85_tag MATCHES "^(36|37|38|39|310|311|312|313|314)$" AND NOT _k85_tag IN_LIST _k85_seen)
        list(APPEND _k85_seen "${_k85_tag}")
        add_test(NAME xxdecompiler_python_k85_${_k85_tag}
            COMMAND "${_k85_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k85.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k85-${_k85_tag}")
        set_tests_properties(xxdecompiler_python_k85_${_k85_tag}
            PROPERTIES TIMEOUT 1800 LABELS "python;compile-only;proof")
    endif()
endforeach()
