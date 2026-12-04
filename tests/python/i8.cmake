# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_i8_publication
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i8_publication.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/i8-publication")
    set_tests_properties(xxdecompiler_python_i8_publication PROPERTIES TIMEOUT 120 LABELS "python;compile-only;proof;3.14")
endif()
