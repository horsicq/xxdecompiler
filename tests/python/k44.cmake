# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k44_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k44_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k44_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k44_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_k44_protected_${_k44_tag}
            COMMAND "${_k44_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k44_protected.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k44-${_k44_tag}")
        set_tests_properties(xxdecompiler_python_k44_protected_${_k44_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
add_executable(xxdecompiler_python_legacy_protected_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_legacy_protected.c")
target_include_directories(xxdecompiler_python_legacy_protected_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_legacy_protected_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_legacy_protected_unit COMMAND xxdecompiler_python_legacy_protected_tests)
