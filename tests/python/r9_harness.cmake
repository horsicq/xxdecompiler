# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_r9_sweep_harness_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_sweep_harness.py")
    set_tests_properties(xxdecompiler_python_r9_sweep_harness_314 PROPERTIES TIMEOUT 60 LABELS "python;compile-only")
endif()
if(XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    list(GET XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS 0 _r9_legacy_python)
    add_test(NAME xxdecompiler_python_r9_sweep_harness_legacy
        COMMAND "${_r9_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_sweep_harness.py")
    set_tests_properties(xxdecompiler_python_r9_sweep_harness_legacy PROPERTIES TIMEOUT 60 LABELS "python;compile-only")
endif()
