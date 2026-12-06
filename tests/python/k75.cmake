# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(_legacy_tag STREQUAL "36")
    add_test(NAME xxdecompiler_python_k75_36
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k75.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k75-36")
    set_tests_properties(xxdecompiler_python_k75_36 PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
endif()
# K75 round 2: inaccessible or deleted loop latches, `while not`, assert tails.
add_test(NAME xxdecompiler_python_k75_loops_${_legacy_tag}
    COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k75_loops.py"
    --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
    --work "${CMAKE_CURRENT_BINARY_DIR}/k75-loops-${_legacy_tag}")
set_tests_properties(xxdecompiler_python_k75_loops_${_legacy_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
