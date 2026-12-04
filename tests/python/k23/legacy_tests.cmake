# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_legacy_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_legacy_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _legacy_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT _legacy_tag MATCHES "^3[6789]$")
        message(FATAL_ERROR "Legacy scope gate requires CPython 3.6-3.9")
    endif()
    add_test(NAME xxdecompiler_python_legacy_scope_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_LIST_DIR}/../test_legacy_scope.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/legacy-scope-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_legacy_scope_${_legacy_tag}
        PROPERTIES TIMEOUT 180 LABELS "python;compile-only;legacy")
endforeach()
