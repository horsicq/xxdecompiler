# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
foreach(_i5_tag IN ITEMS 27 314)
    if(_i5_tag STREQUAL "27")
        set(_i5_python "${XXDECOMPILER_PYTHON27}")
        set(_i5_flags -E -s -B)
    else()
        set(_i5_python "${XXDECOMPILER_PYTHON314}")
        set(_i5_flags -I -B)
    endif()
    if(_i5_python)
        add_test(NAME xxdecompiler_python_i5_review_${_i5_tag}
            COMMAND "${_i5_python}" ${_i5_flags} "${CMAKE_CURRENT_SOURCE_DIR}/test_i5_review.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i5-review-${_i5_tag}")
        set_tests_properties(xxdecompiler_python_i5_review_${_i5_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
endforeach()
