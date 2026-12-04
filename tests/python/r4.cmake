# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_r4_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS XXDECOMPILER_PYTHON314)
    if(NOT EXISTS "${_r4_python}")
        continue()
    endif()
    execute_process(COMMAND "${_r4_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r4_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r4_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_r4_${_r4_tag}
            COMMAND "${_r4_python}" -I -B "${CMAKE_CURRENT_LIST_DIR}/test_r4.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r4-${_r4_tag}")
        set_tests_properties(xxdecompiler_python_r4_${_r4_tag} PROPERTIES TIMEOUT 900 LABELS "python;compile-only;proof")
    endif()
endforeach()
