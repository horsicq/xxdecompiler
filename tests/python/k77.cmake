# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K77: suspension below with/try-finally (3.6-3.8); tests and handler exits threaded across complete
# try/with statements, handler-only for loops and protected constant-test loops (3.6/3.7).
foreach(_k77_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k77_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k77_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k77_tag MATCHES "^(36|37|38)$")
        add_test(NAME xxdecompiler_python_k77_${_k77_tag}
            COMMAND "${_k77_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k77.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k77-${_k77_tag}")
        set_tests_properties(xxdecompiler_python_k77_${_k77_tag}
            PROPERTIES TIMEOUT 900 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
