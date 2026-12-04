if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_314_round4
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_314_round4.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/314-round4")
    set_tests_properties(xxdecompiler_python_314_round4 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;3.14")
endif()
