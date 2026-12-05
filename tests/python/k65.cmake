# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
add_test(NAME xxdecompiler_python_k65_legacy_${_legacy_tag}
    COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k65_legacy.py"
    --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
    --work "${CMAKE_CURRENT_BINARY_DIR}/k65-legacy-${_legacy_tag}")
set_tests_properties(xxdecompiler_python_k65_legacy_${_legacy_tag}
    PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
