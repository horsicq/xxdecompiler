# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_py IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_py}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
                    OUTPUT_VARIABLE _i10_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i10_tag MATCHES "^3[6-9]$")
        add_test(NAME xxdecompiler_python_i10_r6_${_i10_tag}
            COMMAND "${_py}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i10_r6.py"
                    --driver $<TARGET_FILE:xxdecompiler_python_source_driver>
                    --work "${CMAKE_CURRENT_BINARY_DIR}/i10-r6-${_i10_tag}")
        set_tests_properties(xxdecompiler_python_i10_r6_${_i10_tag} PROPERTIES TIMEOUT 120)
    endif()
endforeach()
foreach(_py IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_py}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
                    OUTPUT_VARIABLE _i10_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i10_tag STREQUAL "310")
        add_test(NAME xxdecompiler_python_i10_names_310
            COMMAND "${_py}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i10_names.py"
                    --driver $<TARGET_FILE:xxdecompiler_python_source_driver>
                    --work "${CMAKE_CURRENT_BINARY_DIR}/i10-names-310")
        set_tests_properties(xxdecompiler_python_i10_names_310 PROPERTIES TIMEOUT 120)
        add_test(NAME xxdecompiler_python_i10_r6_310
            COMMAND "${_py}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i10_310.py"
                    --driver $<TARGET_FILE:xxdecompiler_python_source_driver>
                    --work "${CMAKE_CURRENT_BINARY_DIR}/i10-r6-310")
        set_tests_properties(xxdecompiler_python_i10_r6_310 PROPERTIES TIMEOUT 600)
    endif()
endforeach()
