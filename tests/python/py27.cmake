# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
add_executable(xxdecompiler_python_py27_printer "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_py27_print.c")
target_include_directories(xxdecompiler_python_py27_printer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_py27_printer PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_py27_printer_unit COMMAND xxdecompiler_python_py27_printer --unit)
set_tests_properties(xxdecompiler_python_py27_printer_unit PROPERTIES LABELS "python;compile-only" TIMEOUT 30)
if(XXDECOMPILER_PYTHON27)
    if(NOT EXISTS "${XXDECOMPILER_PYTHON27}")
        message(FATAL_ERROR "Configured Python 2.7 interpreter does not exist")
    endif()
    add_test(NAME xxdecompiler_python_compare_mutations_27
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_code.py"
        --work-dir "${CMAKE_CURRENT_BINARY_DIR}/mutations-27")
    add_test(NAME xxdecompiler_python_fixtures_current_27
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_fixtures.py" --check)
    add_test(NAME xxdecompiler_python_py27_print
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_print.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_py27_printer>" --work "${CMAKE_CURRENT_BINARY_DIR}/py27-print")
    set_tests_properties(xxdecompiler_python_compare_mutations_27 xxdecompiler_python_fixtures_current_27
        xxdecompiler_python_py27_print PROPERTIES TIMEOUT 300 LABELS "python;compile-only;py27")
    if(XXDECOMPILER_PY27_CONSOLE)
        add_test(NAME xxdecompiler_python_py27_snapshots
            COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_fixtures.py" --check
            --console "${XXDECOMPILER_PY27_CONSOLE}" --work "${CMAKE_CURRENT_BINARY_DIR}/py27-snapshots")
        set_tests_properties(xxdecompiler_python_py27_snapshots PROPERTIES TIMEOUT 300 LABELS "python;compile-only;py27")
    endif()
endif()
foreach(_oracle_python IN LISTS XXDECOMPILER_PYTHON_COMPARE_INTERPRETERS)
    if(NOT EXISTS "${_oracle_python}")
        message(FATAL_ERROR "Additional comparator interpreter does not exist")
    endif()
    execute_process(COMMAND "${_oracle_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _oracle_tag OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _oracle_result)
    if(NOT _oracle_result EQUAL 0 OR NOT _oracle_tag MATCHES "^3(6|7|8|9|10|11|12|13)$")
        message(FATAL_ERROR "Additional comparator requires CPython 3.6-3.13")
    endif()
    add_test(NAME xxdecompiler_python_compare_extra_${_oracle_tag}
        COMMAND "${_oracle_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_code.py"
        --work-dir "${CMAKE_CURRENT_BINARY_DIR}/mutations-extra-${_oracle_tag}")
    set_tests_properties(xxdecompiler_python_compare_extra_${_oracle_tag} PROPERTIES TIMEOUT 300 LABELS "python;compile-only")
endforeach()
