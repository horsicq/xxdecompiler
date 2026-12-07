# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(_k80_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k80_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_k80_python IN LISTS _k80_interpreters)
    execute_process(COMMAND "${_k80_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k80_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k80_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_k80_${_k80_tag}
            COMMAND "${_k80_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k80.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k80-${_k80_tag}")
        set_tests_properties(xxdecompiler_python_k80_${_k80_tag} PROPERTIES TIMEOUT 2400 LABELS "python;compile-only;proof")
        add_test(NAME xxdecompiler_python_k80r2_${_k80_tag}
            COMMAND "${_k80_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k80r2.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k80r2-${_k80_tag}")
        set_tests_properties(xxdecompiler_python_k80r2_${_k80_tag} PROPERTIES TIMEOUT 2400 LABELS "python;compile-only;proof")
    endif()
endforeach()
