# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K95: real compiled 3.10-3.13 fixtures: exit layout respellings, chained comparisons and asserts before an
# implicit return, nested implicit exit copies, slices in cloned while tests (compile only).
set(_k95_seen "")
foreach(_k95_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k95_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k95_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k95_tag MATCHES "^(310|311|312|313)$" AND NOT _k95_tag IN_LIST _k95_seen)
        list(APPEND _k95_seen "${_k95_tag}")
        add_test(NAME xxdecompiler_python_k95_${_k95_tag}
            COMMAND "${_k95_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k95.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k95-${_k95_tag}")
        set_tests_properties(xxdecompiler_python_k95_${_k95_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
