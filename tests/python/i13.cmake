# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# I13: required no-crash inputs (3.8, 3.10) and the review checks of R9's
# spelling refusals (3.6-3.14).
set(_i13_interpreters ${XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS} ${XXDECOMPILER_PYTHON_INTERPRETERS})
if(XXDECOMPILER_PYTHON314)
    list(APPEND _i13_interpreters "${XXDECOMPILER_PYTHON314}")
endif()
set(_i13_seen "")
foreach(_i13_python IN LISTS _i13_interpreters)
    execute_process(COMMAND "${_i13_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _i13_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_i13_tag MATCHES "^(36|37|38|39|310|311|312|313|314)$" AND NOT _i13_tag IN_LIST _i13_seen)
        list(APPEND _i13_seen "${_i13_tag}")
        if(_i13_tag MATCHES "^(38|310)$")
            add_test(NAME xxdecompiler_python_i13_nocrash_${_i13_tag}
                COMMAND "${_i13_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i13.py"
                --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
                --work "${CMAKE_CURRENT_BINARY_DIR}/i13-nocrash-${_i13_tag}")
            set_tests_properties(xxdecompiler_python_i13_nocrash_${_i13_tag}
                PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
        endif()
        add_test(NAME xxdecompiler_python_i13_review_${_i13_tag}
            COMMAND "${_i13_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i13_review.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i13-review-${_i13_tag}")
        set_tests_properties(xxdecompiler_python_i13_review_${_i13_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
