if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_r5_proofs
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r5_proofs.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/r5-proofs")
    set_tests_properties(xxdecompiler_python_r5_proofs PROPERTIES TIMEOUT 900 LABELS "python;compile-only;proof;3.14")
    add_test(NAME xxdecompiler_python_r5_contexts
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_r5_contexts.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/r5-contexts")
    set_tests_properties(xxdecompiler_python_r5_contexts PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;3.14")
endif()
