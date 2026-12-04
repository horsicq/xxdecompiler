# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k50_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k50_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k50_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k50_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_k50_protected_${_k50_tag}
            COMMAND "${_k50_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k50_protected.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k50-${_k50_tag}")
        set_tests_properties(xxdecompiler_python_k50_protected_${_k50_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
