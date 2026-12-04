# Dedicated driver permits freezing the admission matrix independently.
add_executable(xxdecompiler_python_k56_driver "${CMAKE_CURRENT_SOURCE_DIR}/../python_source_driver.c")
target_link_libraries(xxdecompiler_python_k56_driver PRIVATE xxdecompiler::xxdecompiler)
# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_k56_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k56_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k56_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k56_tag MATCHES "^(36|37|38|39)$")
        add_test(NAME xxdecompiler_python_k56_protected_${_k56_tag}
            COMMAND "${_k56_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k56_protected.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_k56_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k56-${_k56_tag}")
        set_tests_properties(xxdecompiler_python_k56_protected_${_k56_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;legacy")
    endif()
endforeach()
