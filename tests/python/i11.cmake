# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I11: single-fact loop edits that were accepted with mismatching source (3.6-3.9).
foreach(_i11_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_i11_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _i11_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i11_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_i11_${_i11_tag}
            COMMAND "${_i11_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i11.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i11-${_i11_tag}")
        set_tests_properties(xxdecompiler_python_i11_${_i11_tag}
            PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
