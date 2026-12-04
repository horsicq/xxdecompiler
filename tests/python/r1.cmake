# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_r1_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_r1_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r1_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r1_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_r1_epilogues_${_r1_tag}
            COMMAND "${_r1_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r1_epilogues.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r1-${_r1_tag}")
        set_tests_properties(xxdecompiler_python_r1_epilogues_${_r1_tag}
            PROPERTIES TIMEOUT 1200 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
