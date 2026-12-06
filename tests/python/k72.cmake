if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_k72
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k72.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k72")
    set_tests_properties(xxdecompiler_python_k72 PROPERTIES TIMEOUT 240 LABELS "python;compile-only;proof;3.14")
endif()
