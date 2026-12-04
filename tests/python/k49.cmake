# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_py27_remainder
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_remainder.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/py27-remainder")
    set_tests_properties(xxdecompiler_python_py27_remainder PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27;proof")
    if(XXDECOMPILER_PY27_CONSOLE)
        add_test(NAME xxdecompiler_python_py27_remainder_snapshots
            COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_py27_fixtures.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/k49" --check
            --console "${XXDECOMPILER_PY27_CONSOLE}" --work "${CMAKE_CURRENT_BINARY_DIR}/py27-remainder-snapshots")
        set_tests_properties(xxdecompiler_python_py27_remainder_snapshots PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    endif()
endif()
