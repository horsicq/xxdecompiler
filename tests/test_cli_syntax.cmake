# Copyright (c) 2026 horsicq@gmail.com
# SPDX-License-Identifier: MIT
if(NOT DEFINED XXDECOMPILE OR NOT DEFINED FIXTURE OR NOT DEFINED OUTPUT_DIR)
    message(FATAL_ERROR "XXDECOMPILE, FIXTURE and OUTPUT_DIR are required")
endif()

file(MAKE_DIRECTORY "${OUTPUT_DIR}")
execute_process(COMMAND "${XXDECOMPILE}" "${FIXTURE}" --decompile 0x06000004
    RESULT_VARIABLE default_result OUTPUT_VARIABLE default_source ERROR_VARIABLE default_error)
execute_process(COMMAND "${XXDECOMPILE}" "${FIXTURE}" --decompile 0x06000004 --syntax default
    RESULT_VARIABLE explicit_result OUTPUT_VARIABLE explicit_source ERROR_VARIABLE explicit_error)
execute_process(COMMAND "${XXDECOMPILE}" "${FIXTURE}" --decompile 0x06000004 --syntax ilspy
    RESULT_VARIABLE ilspy_result OUTPUT_VARIABLE ilspy_source ERROR_VARIABLE ilspy_error)
if(NOT default_result EQUAL 0 OR NOT explicit_result EQUAL 0 OR NOT ilspy_result EQUAL 0)
    message(FATAL_ERROR "Syntax decompilation failed: ${default_error}${explicit_error}${ilspy_error}")
endif()
if(NOT "${default_source}" STREQUAL "${explicit_source}")
    message(FATAL_ERROR "--syntax default changed the implicit default source")
endif()
if(NOT default_source MATCHES "this\\[int arg0\\]" OR NOT default_source MATCHES "return arg0;")
    message(FATAL_ERROR "Default parameter naming changed: ${default_source}")
endif()
if(NOT ilspy_source MATCHES "this\\[int index\\]" OR NOT ilspy_source MATCHES "return index;")
    message(FATAL_ERROR "ILSpy syntax did not reach file-level decompilation: ${ilspy_source}")
endif()

set(bad_output "${OUTPUT_DIR}/invalid-syntax.cs")
file(REMOVE "${bad_output}")
execute_process(COMMAND "${XXDECOMPILE}" "${FIXTURE}" --syntax invalid --output "${bad_output}"
    RESULT_VARIABLE bad_result OUTPUT_VARIABLE bad_source ERROR_VARIABLE bad_error)
if(NOT bad_result EQUAL 2 OR NOT bad_source STREQUAL "" OR NOT bad_error MATCHES "Invalid value for --syntax" OR EXISTS "${bad_output}")
    message(FATAL_ERROR "Unknown syntax was not rejected safely: ${bad_result}: ${bad_source}${bad_error}")
endif()

# A raw non-.NET method must not silently ignore an ILSpy output request.
set(raw_input "${OUTPUT_DIR}/non-dotnet.raw")
file(WRITE "${raw_input}" "raw")
execute_process(COMMAND "${XXDECOMPILE}" "${raw_input}" --family dex --syntax ilspy --output "${bad_output}"
    RESULT_VARIABLE family_result OUTPUT_VARIABLE family_source ERROR_VARIABLE family_error)
if(NOT family_result EQUAL 1 OR NOT family_source STREQUAL "" OR NOT family_error MATCHES "syntax" OR EXISTS "${bad_output}")
    message(FATAL_ERROR "Non-.NET ILSpy syntax was not rejected safely: ${family_result}: ${family_source}${family_error}")
endif()
message(STATUS "CLI syntax selection preserves default output and isolates ILSpy reconstruction")
