# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(_k76_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k76_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_k76_python IN LISTS _k76_interpreters)
    execute_process(COMMAND "${_k76_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k76_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k76_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_k76_${_k76_tag}
            COMMAND "${_k76_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k76.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k76-${_k76_tag}")
        set_tests_properties(xxdecompiler_python_k76_${_k76_tag} PROPERTIES TIMEOUT 2400 LABELS "python;compile-only;proof")
    endif()
endforeach()
