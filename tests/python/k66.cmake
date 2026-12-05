# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K66: one-fact refusal tests for block-stack protected code, 3.6-3.10 (compile only).
foreach(_k66_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k66_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k66_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k66_tag MATCHES "^(36|37|38|39|310)$" AND NOT TEST xxdecompiler_python_k66_${_k66_tag})
        add_test(NAME xxdecompiler_python_k66_${_k66_tag}
            COMMAND "${_k66_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k66.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k66-${_k66_tag}")
        set_tests_properties(xxdecompiler_python_k66_${_k66_tag}
            PROPERTIES TIMEOUT 300 LABELS "python;compile-only;proof")
    endif()
endforeach()
