# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I11b: checks from the review of K76's refusals (3.10-3.14).
set(_i11b_interpreters ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _i11b_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
foreach(_i11b_python IN LISTS _i11b_interpreters)
    execute_process(COMMAND "${_i11b_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _i11b_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i11b_tag MATCHES "^(310|311|312|313|314)$")
        add_test(NAME xxdecompiler_python_i11b_${_i11b_tag}
            COMMAND "${_i11b_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i11b.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i11b-${_i11b_tag}")
        set_tests_properties(xxdecompiler_python_i11b_${_i11b_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
