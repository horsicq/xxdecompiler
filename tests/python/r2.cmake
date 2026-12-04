# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
add_test(NAME xxdecompiler_python_r2_metadata_${_legacy_tag}
    COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r2_legacy_metadata.py"
    --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
    --work "${CMAKE_CURRENT_BINARY_DIR}/r2-metadata-${_legacy_tag}")
set_tests_properties(xxdecompiler_python_r2_metadata_${_legacy_tag}
    PROPERTIES TIMEOUT 240 LABELS "python;compile-only;legacy;proof")
add_test(NAME xxdecompiler_python_r2_k51_proofs_${_legacy_tag}
    COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r2_k51_proofs.py"
    --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
    --work "${CMAKE_CURRENT_BINARY_DIR}/r2-k51-proofs-${_legacy_tag}")
set_tests_properties(xxdecompiler_python_r2_k51_proofs_${_legacy_tag}
    PROPERTIES TIMEOUT 1200 LABELS "python;compile-only;legacy;proof")
