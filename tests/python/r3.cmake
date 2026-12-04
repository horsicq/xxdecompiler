# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# R3: negative tests for the K52 protected-suite proofs (compile only).
foreach(_r3_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_r3_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r3_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r3_tag MATCHES "^(310|311|312|313)$")
        add_test(NAME xxdecompiler_python_r3_${_r3_tag}
            COMMAND "${_r3_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r3.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r3-${_r3_tag}")
        set_tests_properties(xxdecompiler_python_r3_${_r3_tag}
            PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof")
    endif()
endforeach()
