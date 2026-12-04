# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
add_executable(xxdecompiler_python_table_proof_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_table_proof.c")
target_include_directories(xxdecompiler_python_table_proof_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_table_proof_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_k61_unit COMMAND xxdecompiler_python_table_proof_tests)
set_tests_properties(xxdecompiler_python_k61_unit PROPERTIES TIMEOUT 60 LABELS "python;proof")
set(_k61_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _k61_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_k61_python IN LISTS _k61_interpreters)
    execute_process(COMMAND "${_k61_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k61_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k61_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_k61_${_k61_tag}
            COMMAND "${_k61_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k61.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k61-${_k61_tag}")
        set_tests_properties(xxdecompiler_python_k61_${_k61_tag}
            PROPERTIES TIMEOUT 900 LABELS "python;compile-only;proof")
    endif()
endforeach()
