# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# R6: one-fact refusal tests for the wave-8 Python 3.6-3.9 proofs (K63, K64, K65), compile only.
foreach(_r6_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_r6_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r6_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r6_tag MATCHES "^(36|37|38|39)$" AND NOT TEST xxdecompiler_python_r6_wave8_${_r6_tag})
        add_test(NAME xxdecompiler_python_r6_wave8_${_r6_tag}
            COMMAND "${_r6_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r6_wave8.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r6-wave8-${_r6_tag}")
        set_tests_properties(xxdecompiler_python_r6_wave8_${_r6_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
