# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(_legacy_tag MATCHES "^(36|37|38|39)$")
    add_test(NAME xxdecompiler_python_k87_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k87.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k87-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_k87_${_legacy_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
endif()
# 3.10-3.12 (test_k87m.py): registered once, from the configured interpreters.
get_property(_k87m_done GLOBAL PROPERTY XXDECOMPILER_K87M_REGISTERED)
if(NOT _k87m_done)
    set_property(GLOBAL PROPERTY XXDECOMPILER_K87M_REGISTERED TRUE)
    foreach(_k87m_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
        execute_process(COMMAND "${_k87m_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
            OUTPUT_VARIABLE _k87m_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(_k87m_tag MATCHES "^(310|311|312)$")
            add_test(NAME xxdecompiler_python_k87m_${_k87m_tag}
                COMMAND "${_k87m_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k87m.py"
                --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
                --work "${CMAKE_CURRENT_BINARY_DIR}/k87m-${_k87m_tag}")
            set_tests_properties(xxdecompiler_python_k87m_${_k87m_tag} PROPERTIES TIMEOUT 2400 LABELS "python;compile-only;proof")
        endif()
    endforeach()
endif()
