# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(_legacy_tag MATCHES "^(36|37|38)$")
    add_test(NAME xxdecompiler_python_k78_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k78.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k78-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_k78_${_legacy_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
    add_test(NAME xxdecompiler_python_k78_review_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k78_review.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k78-review-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_k78_review_${_legacy_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
endif()
