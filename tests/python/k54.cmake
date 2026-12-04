if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_k54
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k54.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k54")
    set_tests_properties(xxdecompiler_python_k54 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;3.14")
endif()
