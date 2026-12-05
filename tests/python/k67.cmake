# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(_k67_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k67_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_k67_python IN LISTS _k67_interpreters)
    execute_process(COMMAND "${_k67_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k67_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k67_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_k67_${_k67_tag}
            COMMAND "${_k67_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k67.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k67-${_k67_tag}")
        set_tests_properties(xxdecompiler_python_k67_${_k67_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof")
    endif()
endforeach()
