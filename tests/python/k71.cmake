# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(_k71_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k71_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_k71_python IN LISTS _k71_interpreters)
    execute_process(COMMAND "${_k71_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k71_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k71_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_k71_${_k71_tag}
            COMMAND "${_k71_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k71.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k71-${_k71_tag}")
        set_tests_properties(xxdecompiler_python_k71_${_k71_tag} PROPERTIES TIMEOUT 300 LABELS "python;compile-only;proof")
    endif()
endforeach()
