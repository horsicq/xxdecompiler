# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_k62_py27
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k62_history.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/k62-py27")
    set_tests_properties(xxdecompiler_python_k62_py27 PROPERTIES TIMEOUT 240 LABELS "python;compile-only;py27;proof")
    if(XXDECOMPILER_PY27_CONSOLE)
        add_test(NAME xxdecompiler_python_k62_py27_snapshots
            COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_py27_fixtures.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/k62_py27" --check --console "${XXDECOMPILER_PY27_CONSOLE}"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k62-py27-snapshots")
        set_tests_properties(xxdecompiler_python_k62_py27_snapshots PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    endif()
endif()
foreach(_k62_py IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k62_py}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k62_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k62_tag STREQUAL "36")
        add_test(NAME xxdecompiler_python_k62_frozen_36
            COMMAND "${_k62_py}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k62_frozen.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/k62-frozen-36" --snapshots)
        set_tests_properties(xxdecompiler_python_k62_frozen_36 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;legacy;proof")
    endif()
endforeach()
