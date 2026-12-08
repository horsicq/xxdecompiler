# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K81: terminal bound handlers, try statements at the end of an if arm (3.6/3.7) and try/except/else
# statements whose handlers leave through a label behind the else suite (3.6-3.8).
foreach(_k81_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k81_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k81_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k81_tag MATCHES "^(36|37|38)$")
        add_test(NAME xxdecompiler_python_k81_${_k81_tag}
            COMMAND "${_k81_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k81.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k81-${_k81_tag}")
        set_tests_properties(xxdecompiler_python_k81_${_k81_tag}
            PROPERTIES TIMEOUT 1800 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
