# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k79_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k79_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k79_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k79_tag MATCHES "^(310|311|312|313)$")
        add_test(NAME xxdecompiler_python_k79_${_k79_tag}
            COMMAND "${_k79_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k79.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k79-${_k79_tag}")
        set_tests_properties(xxdecompiler_python_k79_${_k79_tag} PROPERTIES TIMEOUT 2400 LABELS "python;compile-only;proof")
    endif()
endforeach()
