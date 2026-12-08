# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K83: the 3.6/3.7 asynchronous iteration protocol (async for, async comprehensions) and
# suspension inside try/except-only regions (3.6-3.8).
foreach(_k83_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k83_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k83_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k83_tag MATCHES "^(36|37|38)$")
        add_test(NAME xxdecompiler_python_k83_${_k83_tag}
            COMMAND "${_k83_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k83.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k83-${_k83_tag}")
        set_tests_properties(xxdecompiler_python_k83_${_k83_tag}
            PROPERTIES TIMEOUT 900 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
