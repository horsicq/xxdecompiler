# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k59_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k59_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k59_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k59_tag MATCHES "^(312|313)$")
        add_test(NAME xxdecompiler_python_k59_${_k59_tag}
            COMMAND "${_k59_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k59.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k59-${_k59_tag}")
        set_tests_properties(xxdecompiler_python_k59_${_k59_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
endforeach()
if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_k59_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k59.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k59-314")
    set_tests_properties(xxdecompiler_python_k59_314 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;3.14")
endif()
