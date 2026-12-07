# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
set(_r9_interpreters ${XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS} ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _r9_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_r9_seen "")
foreach(_r9_python IN LISTS _r9_interpreters)
    execute_process(COMMAND "${_r9_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r9_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r9_tag MATCHES "^(36|37|38|39|310|311|312|313|314)$" AND NOT _r9_tag IN_LIST _r9_seen)
        list(APPEND _r9_seen "${_r9_tag}")
        add_test(NAME xxdecompiler_python_r9_${_r9_tag}
            COMMAND "${_r9_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r9.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r9-${_r9_tag}")
        set_tests_properties(xxdecompiler_python_r9_${_r9_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
        if(_r9_tag MATCHES "^(311|314)$")
            add_test(NAME xxdecompiler_python_r9_gainbank_${_r9_tag}
                COMMAND "${_r9_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r9_gainbank.py"
                --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
                --work "${CMAKE_CURRENT_BINARY_DIR}/r9-gainbank-${_r9_tag}")
            set_tests_properties(xxdecompiler_python_r9_gainbank_${_r9_tag}
                PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
        endif()
    endif()
endforeach()
