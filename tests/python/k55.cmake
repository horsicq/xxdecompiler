# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_k55_py27
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k55_history.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/k55-py27")
    set_tests_properties(xxdecompiler_python_k55_py27 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27;proof")
    if(XXDECOMPILER_PY27_CONSOLE)
        add_test(NAME xxdecompiler_python_k55_py27_snapshots
            COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_py27_fixtures.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/k55_py27" --check
            --console "${XXDECOMPILER_PY27_CONSOLE}" --work "${CMAKE_CURRENT_BINARY_DIR}/k55-py27-snapshots")
        set_tests_properties(xxdecompiler_python_k55_py27_snapshots PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    endif()
endif()
foreach(_k55_py IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_k55_py}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k55_tag OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _k55_query)
    if(_k55_query EQUAL 0 AND _k55_tag MATCHES "^3[6-9]$")
        add_test(NAME xxdecompiler_python_k55_history_${_k55_tag}
            COMMAND "${_k55_py}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k55_history.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k55-history-${_k55_tag}" --snapshots)
        set_tests_properties(xxdecompiler_python_k55_history_${_k55_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only;legacy;proof")
    endif()
endforeach()
