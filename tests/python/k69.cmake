# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k69_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k69_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k69_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k69_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_k69_${_k69_tag}
            COMMAND "${_k69_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k69.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k69-${_k69_tag}")
        set_tests_properties(xxdecompiler_python_k69_${_k69_tag}
            PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
