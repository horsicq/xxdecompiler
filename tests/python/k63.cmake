# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K63: provenance of unreachable compiler epilogues (3.6-3.9), compile only.
foreach(_k63_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k63_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k63_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k63_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_k63_provenance_${_k63_tag}
            COMMAND "${_k63_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k63_provenance.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k63-${_k63_tag}")
        set_tests_properties(xxdecompiler_python_k63_provenance_${_k63_tag}
            PROPERTIES TIMEOUT 1200 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
