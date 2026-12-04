# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
add_executable(xxdecompiler_python_k52_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_k52.c")
target_include_directories(xxdecompiler_python_k52_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_k52_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_k52_unit COMMAND xxdecompiler_python_k52_tests)
set_tests_properties(xxdecompiler_python_k52_unit PROPERTIES TIMEOUT 60 LABELS "python;proof")
foreach(_k52_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k52_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k52_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k52_tag MATCHES "^(310|311|312|313)$")
        add_test(NAME xxdecompiler_python_k52_${_k52_tag}
            COMMAND "${_k52_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k52.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k52-${_k52_tag}")
        set_tests_properties(xxdecompiler_python_k52_${_k52_tag}
            PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof")
    endif()
endforeach()
