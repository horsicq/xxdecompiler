# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K86: line-table, constant and exception-table edits F1 accepted
# with a mismatch end verified or refused (3.10-3.14, compile only).
set(_k86_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k86_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_k86_seen "")
foreach(_k86_python IN LISTS _k86_interpreters)
    execute_process(COMMAND "${_k86_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k86_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k86_tag MATCHES "^(310|311|312|313|314)$" AND NOT _k86_tag IN_LIST _k86_seen)
        list(APPEND _k86_seen "${_k86_tag}")
        add_test(NAME xxdecompiler_python_k86_${_k86_tag}
            COMMAND "${_k86_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k86.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k86-${_k86_tag}")
        set_tests_properties(xxdecompiler_python_k86_${_k86_tag}
            PROPERTIES TIMEOUT 1800 LABELS "python;compile-only;proof")
    endif()
endforeach()
# K86 3.6-3.9: peephole pool and branch facts (compile only).
foreach(_k86_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k86_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k86_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k86_tag MATCHES "^(36|37|38|39)$" AND NOT TEST xxdecompiler_python_k86_legacy_${_k86_tag})
        add_test(NAME xxdecompiler_python_k86_legacy_${_k86_tag}
            COMMAND "${_k86_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k86_legacy.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k86-legacy-${_k86_tag}")
        set_tests_properties(xxdecompiler_python_k86_legacy_${_k86_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
