# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k74_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k74_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k74_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k74_tag MATCHES "^(36|37)$")
        add_test(NAME xxdecompiler_python_k74_${_k74_tag}
            COMMAND "${_k74_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k74.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k74-${_k74_tag}")
        set_tests_properties(xxdecompiler_python_k74_${_k74_tag}
            PROPERTIES TIMEOUT 480 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
