# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(XXDECOMPILER_PYTHON_SYNTAX_INTERPRETERS "${XXDECOMPILER_PYTHON_INTERPRETERS}" CACHE STRING
    "Matching CPython 3.6-3.13 executables for compile-only release syntax tests")
add_executable(xxdecompiler_python_syntax_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_syntax.c")
target_include_directories(xxdecompiler_python_syntax_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_syntax_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_syntax_unit COMMAND xxdecompiler_python_syntax_tests)
set_tests_properties(xxdecompiler_python_syntax_unit PROPERTIES LABELS "python;compile-only")
foreach(_syntax_python IN LISTS XXDECOMPILER_PYTHON_SYNTAX_INTERPRETERS)
    execute_process(COMMAND "${_syntax_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        RESULT_VARIABLE _syntax_rc OUTPUT_VARIABLE _syntax_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT _syntax_rc EQUAL 0 OR NOT _syntax_tag MATCHES "^3(6|7|8|9|10|11|12|13)$")
        message(FATAL_ERROR "Release syntax oracle requires matching CPython 3.6-3.13: ${_syntax_python}")
    endif()
    add_test(NAME xxdecompiler_python_release_syntax_${_syntax_tag}
        COMMAND "${_syntax_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_syntax.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/release-syntax-${_syntax_tag}")
    add_test(NAME xxdecompiler_python_release_syntax_oracle_${_syntax_tag}
        COMMAND "${_syntax_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_syntax_oracle.py"
        --work "${CMAKE_CURRENT_BINARY_DIR}/release-syntax-oracle-${_syntax_tag}")
    set_tests_properties(xxdecompiler_python_release_syntax_${_syntax_tag}
        xxdecompiler_python_release_syntax_oracle_${_syntax_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
endforeach()
