# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_i6_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS XXDECOMPILER_PYTHON314)
    execute_process(COMMAND "${_i6_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _i6_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i6_tag MATCHES "^(313|314)$")
        add_test(NAME xxdecompiler_python_i6_static_attributes_${_i6_tag}
            COMMAND "${_i6_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i6_static_attributes.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i6-static-attributes-${_i6_tag}")
        set_tests_properties(xxdecompiler_python_i6_static_attributes_${_i6_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
    if(_i6_tag MATCHES "^(310|311|312|313)$")
        add_test(NAME xxdecompiler_python_i6_open_spans_${_i6_tag}
            COMMAND "${_i6_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i6_open_spans.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i6-open-spans-${_i6_tag}")
        set_tests_properties(xxdecompiler_python_i6_open_spans_${_i6_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
endforeach()
