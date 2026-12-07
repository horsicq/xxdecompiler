# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# R8: review refusals (accepted mismatches closed by refusal), 3.6-3.9, 3.11, 3.14.
set(_r8_interpreters ${XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS} ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _r8_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_r8_seen "")
foreach(_r8_python IN LISTS _r8_interpreters)
    execute_process(COMMAND "${_r8_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _r8_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_r8_tag MATCHES "^(36|37|38|39|311|314)$" AND NOT _r8_tag IN_LIST _r8_seen)
        list(APPEND _r8_seen "${_r8_tag}")
        add_test(NAME xxdecompiler_python_r8_${_r8_tag}
            COMMAND "${_r8_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r8.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/r8-${_r8_tag}")
        set_tests_properties(xxdecompiler_python_r8_${_r8_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
