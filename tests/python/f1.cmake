# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# F1: an entered loop latch is a printed continue; line markers before a
# finally copy; 3.10 closure lambda call arguments (3.10-3.14, compile only).
set(_f1_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _f1_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_f1_seen "")
foreach(_f1_python IN LISTS _f1_interpreters)
    execute_process(COMMAND "${_f1_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _f1_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_f1_tag MATCHES "^(310|311|312|313|314)$" AND NOT _f1_tag IN_LIST _f1_seen)
        list(APPEND _f1_seen "${_f1_tag}")
        add_test(NAME xxdecompiler_python_f1_${_f1_tag}
            COMMAND "${_f1_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_f1.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/f1-${_f1_tag}")
        set_tests_properties(xxdecompiler_python_f1_${_f1_tag}
            PROPERTIES TIMEOUT 1800 LABELS "python;compile-only;proof")
    endif()
endforeach()
