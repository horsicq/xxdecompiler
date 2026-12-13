# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
include("${CMAKE_CURRENT_LIST_DIR}/k23/legacy_tests.cmake")
add_executable(xxdecompiler_python_detached_api "${CMAKE_CURRENT_SOURCE_DIR}/../python_detached_api.c")
target_link_libraries(xxdecompiler_python_detached_api PRIVATE xxdecompiler::xxdecompiler)
add_executable(xxdecompiler_python_selection_driver "${CMAKE_CURRENT_SOURCE_DIR}/../python_selection_driver.c")
target_link_libraries(xxdecompiler_python_selection_driver PRIVATE xxdecompiler::xxdecompiler)
add_executable(xxdecompiler_python_elif_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_elif.c")
target_include_directories(xxdecompiler_python_elif_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_elif_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_elif_unit COMMAND xxdecompiler_python_elif_tests)
add_executable(xxdecompiler_python_printer_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_printer.c")
target_include_directories(xxdecompiler_python_printer_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_printer_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_fixtures_integrity COMMAND "${CMAKE_COMMAND}"
    "-DROOT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    "-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/manifests/fixtures.json"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/fixtures_current.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/release_syntax.cmake")
set(_index 0)
foreach(_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    if(NOT EXISTS "${_python}")
        message(FATAL_ERROR "Configured Python interpreter does not exist: ${_python}")
    endif()
    math(EXPR _index "${_index} + 1")
    execute_process(COMMAND "${_python}" -I -B -c "import sys; print('%d.%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _release OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_release STREQUAL "3.10" OR _release STREQUAL "3.11" OR _release STREQUAL "3.12" OR _release STREQUAL "3.13")
        add_test(NAME xxdecompiler_python_creation_${_index}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_creation.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/creation-${_index}")
        set_tests_properties(xxdecompiler_python_creation_${_index} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
    endif()
    if(_release STREQUAL "3.12")
        add_test(NAME xxdecompiler_python_releases
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_releases.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/releases")
        set_tests_properties(xxdecompiler_python_releases PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_release_integration
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_integration.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/release-integration")
        set_tests_properties(xxdecompiler_python_release_integration PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
    endif()
    string(REPLACE "." "" _tag "${_release}")
    if(_release STREQUAL "3.10" OR _release STREQUAL "3.11")
        add_test(NAME xxdecompiler_python_integrated_recovery_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_integrated_recovery.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/integrated-recovery-${_tag}")
        set_tests_properties(xxdecompiler_python_integrated_recovery_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
    endif()
    if(_release MATCHES "^3\\.(10|11|12|13)$")
        add_test(NAME xxdecompiler_python_protected_loops_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_protected_loops.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/protected-loops-${_tag}")
        set_tests_properties(xxdecompiler_python_protected_loops_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_open_spans_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_open_spans.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/open-spans-${_tag}")
        set_tests_properties(xxdecompiler_python_open_spans_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_protected_flow_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_protected_flow.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/protected-flow-${_tag}")
        set_tests_properties(xxdecompiler_python_protected_flow_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_integrated_guards_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_integrated_guards.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/integrated-guards-${_tag}")
        set_tests_properties(xxdecompiler_python_integrated_guards_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_proof_gaps_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_proof_gaps.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --selection "$<TARGET_FILE:xxdecompiler_python_selection_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/proof-gaps-${_tag}")
        set_tests_properties(xxdecompiler_python_proof_gaps_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_values_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_values.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/values-${_tag}")
        set_tests_properties(xxdecompiler_python_values_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_i4_review_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i4_review.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i4-review-${_tag}")
        set_tests_properties(xxdecompiler_python_i4_review_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
        add_test(NAME xxdecompiler_python_tail_k33_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_tail_k33.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/tail-k33-${_tag}")
        set_tests_properties(xxdecompiler_python_tail_k33_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_protected_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_protected.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/protected-${_tag}")
        set_tests_properties(xxdecompiler_python_protected_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_k32_shapes_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k32_shapes.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k32-shapes-${_tag}")
        set_tests_properties(xxdecompiler_python_k32_shapes_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_table_history_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_table_history.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/table-history-${_tag}")
        set_tests_properties(xxdecompiler_python_table_history_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_shapes_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_shapes.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/shapes-${_tag}")
        set_tests_properties(xxdecompiler_python_shapes_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_binding_tail_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_binding_tail.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/binding-tail-${_tag}")
        set_tests_properties(xxdecompiler_python_binding_tail_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_k21_tail_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k21_tail.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k21-tail-${_tag}")
        set_tests_properties(xxdecompiler_python_k21_tail_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_exception_tail_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_exception_tail.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/exception-tail-${_tag}")
        set_tests_properties(xxdecompiler_python_exception_tail_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_merged_lanes_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_merged_lanes.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/merged-lanes-${_tag}")
        set_tests_properties(xxdecompiler_python_merged_lanes_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_elif_selection_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_elif_selection.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --selection "$<TARGET_FILE:xxdecompiler_python_selection_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/elif-selection-${_tag}")
        set_tests_properties(xxdecompiler_python_elif_selection_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_remnants_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_remnants.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/remnants-${_tag}")
        set_tests_properties(xxdecompiler_python_remnants_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_branches_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_branches.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/branches-${_tag}")
        set_tests_properties(xxdecompiler_python_branches_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_skeleton_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_skeleton.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/skeleton-${_tag}")
        set_tests_properties(xxdecompiler_python_skeleton_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_k42_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k42.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k42-${_tag}")
        set_tests_properties(xxdecompiler_python_k42_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_k48_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k48.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k48-${_tag}")
        set_tests_properties(xxdecompiler_python_k48_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_k53_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k53.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k53-${_tag}")
        set_tests_properties(xxdecompiler_python_k53_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_plain_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_plain.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/plain-${_tag}")
        set_tests_properties(xxdecompiler_python_plain_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_bindings_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_bindings.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/bindings-${_tag}")
        set_tests_properties(xxdecompiler_python_bindings_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_printer_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_printer.py"
            --printer "$<TARGET_FILE:xxdecompiler_python_printer_tests>"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/printer-${_tag}")
        set_tests_properties(xxdecompiler_python_printer_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_compose_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compose.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/compose-${_tag}")
        set_tests_properties(xxdecompiler_python_compose_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_detached_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_detached.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --api "$<TARGET_FILE:xxdecompiler_python_detached_api>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/detached-${_tag}")
        set_tests_properties(xxdecompiler_python_detached_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_tail_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_tail.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/tail-${_tag}")
        set_tests_properties(xxdecompiler_python_tail_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        if(NOT _release STREQUAL "3.10")
            add_test(NAME xxdecompiler_python_star_${_tag}
                COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_star.py"
                --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
                --work "${CMAKE_CURRENT_BINARY_DIR}/star-${_tag}")
            set_tests_properties(xxdecompiler_python_star_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        endif()
        add_test(NAME xxdecompiler_python_merged_protocols_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_merged_protocols.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/merged-${_tag}")
        set_tests_properties(xxdecompiler_python_merged_protocols_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_cleanup_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_cleanup.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/cleanup-${_tag}")
        set_tests_properties(xxdecompiler_python_cleanup_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_pending_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_pending.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/pending-${_tag}")
        set_tests_properties(xxdecompiler_python_pending_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_protocol_integration_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_protocol_integration.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/integration-${_tag}")
        set_tests_properties(xxdecompiler_python_protocol_integration_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_p6p7_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_p6p7.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/p6p7-${_tag}")
        set_tests_properties(xxdecompiler_python_p6p7_${_tag} PROPERTIES TIMEOUT 180 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_match_types_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_match_types.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/match-types-${_tag}")
        set_tests_properties(xxdecompiler_python_match_types_${_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_source_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_source.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/source-${_tag}")
        set_tests_properties(xxdecompiler_python_source_${_tag} PROPERTIES TIMEOUT 240 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_corpus_shapes_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_corpus_shapes.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/corpus-shapes-${_tag}")
        set_tests_properties(xxdecompiler_python_corpus_shapes_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_partial_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_partial.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/partial-${_tag}")
        set_tests_properties(xxdecompiler_python_partial_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
        add_test(NAME xxdecompiler_python_generators_${_tag}
            COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_generators.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/generators-${_tag}")
        set_tests_properties(xxdecompiler_python_generators_${_tag} PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
    endif()
    add_test(NAME xxdecompiler_python_legacy_compile_only_${_index}
        COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_legacy_compile_only.py"
        --generator "$<TARGET_FILE:xxdecompiler_python_tests>"
        --fixture-script "${CMAKE_CURRENT_SOURCE_DIR}/../python_roundtrip.py"
        --work "${CMAKE_CURRENT_BINARY_DIR}/legacy-compile-${_index}")
    set_tests_properties(xxdecompiler_python_legacy_compile_only_${_index} PROPERTIES TIMEOUT 120 LABELS "python;compile-only;legacy")
    add_test(NAME xxdecompiler_python_archives_${_index}
        COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_archives.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_archive_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/archives-${_index}")
    set_tests_properties(xxdecompiler_python_archives_${_index} PROPERTIES TIMEOUT 180 LABELS "python;compile-only;containers")
    add_test(NAME xxdecompiler_python_compare_mutations_${_index}
        COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_code.py"
        --work-dir "${CMAKE_CURRENT_BINARY_DIR}/mutations-${_index}")
    add_test(NAME xxdecompiler_python_fixtures_current_${_index}
        COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/make_fixtures.py" --check)
    add_test(NAME xxdecompiler_python_machinery_${_index}
        COMMAND "${_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_machinery.py"
        --work-dir "${CMAKE_CURRENT_BINARY_DIR}/machinery-${_index}")
    set_tests_properties(xxdecompiler_python_compare_mutations_${_index}
        xxdecompiler_python_fixtures_current_${_index} xxdecompiler_python_machinery_${_index}
        PROPERTIES TIMEOUT 120 LABELS "python;compile-only")
endforeach()

# Optional matching interpreters for the legacy compile-only history and protocol gates.
# Paths are supplied by the build, never embedded in fixtures or the library.
set(XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS "" CACHE STRING "CPython 3.6-3.9 executables for legacy history tests")
foreach(_legacy_python IN LISTS XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS)
    execute_process(COMMAND "${_legacy_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        RESULT_VARIABLE _legacy_rc OUTPUT_VARIABLE _legacy_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT _legacy_rc EQUAL 0 OR NOT _legacy_tag MATCHES "^3[6789]$")
        message(FATAL_ERROR "Legacy history gate requires CPython 3.6-3.9: ${_legacy_python}")
    endif()
    add_test(NAME xxdecompiler_python_legacy_history_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_legacy_history.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/legacy-history-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_legacy_history_${_legacy_tag}
        PROPERTIES TIMEOUT 120 LABELS "python;compile-only;legacy")
    add_test(NAME xxdecompiler_python_release_guards_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_guards.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/release-guards-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_release_guards_${_legacy_tag}
        PROPERTIES TIMEOUT 120 LABELS "python;compile-only;legacy")
    add_test(NAME xxdecompiler_python_legacy_protocols_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_legacy_protocols.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/legacy-protocols-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_legacy_protocols_${_legacy_tag}
        PROPERTIES TIMEOUT 180 LABELS "python;compile-only;legacy")
    include("${CMAKE_CURRENT_SOURCE_DIR}/legacy_cleanup_k39.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k45.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k51.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/r2.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k57.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k65.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k70.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k75.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k78.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k82.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k84.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k87.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k89.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k92.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k93.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/k96.cmake") # K96
    include("${CMAKE_CURRENT_SOURCE_DIR}/k99.cmake") # K99
    # K40: placement of inaccessible jumps, 3.6 scalar fold history, threaded loop-tail tests.
    add_test(NAME xxdecompiler_python_k40_legacy_${_legacy_tag}
        COMMAND "${_legacy_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k40_legacy.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/k40-legacy-${_legacy_tag}")
    set_tests_properties(xxdecompiler_python_k40_legacy_${_legacy_tag}
        PROPERTIES TIMEOUT 180 LABELS "python;compile-only;legacy")
endforeach()

set(XXDECOMPILER_PYTHON27 "" CACHE FILEPATH "Optional CPython 2.7 compile-only interpreter")
set(XXDECOMPILER_PYTHON27_HARNESS "" CACHE PATH "Legacy compatibility argument; tests use the in-tree strict comparator")
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_py27_straight
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_straight.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/py27-straight"
        --harness "${XXDECOMPILER_PYTHON27_HARNESS}")
    set_tests_properties(xxdecompiler_python_py27_straight PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    add_test(NAME xxdecompiler_python_py27_flow
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_flow.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/py27-flow"
        --harness "${XXDECOMPILER_PYTHON27_HARNESS}")
    set_tests_properties(xxdecompiler_python_py27_flow PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    add_test(NAME xxdecompiler_python_py27_protected
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_protected.py"
          --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
          --work "${CMAKE_CURRENT_BINARY_DIR}/py27-protected"
          --harness "${XXDECOMPILER_PYTHON27_HARNESS}")
    set_tests_properties(xxdecompiler_python_py27_protected PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    if(XXDECOMPILER_PY27_CONSOLE)
      add_test(NAME xxdecompiler_python_py27_protected_snapshots
          COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_py27_fixtures.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/py27_protected" --check
            --console "${XXDECOMPILER_PY27_CONSOLE}" --work "${CMAKE_CURRENT_BINARY_DIR}/py27-protected-snapshots")
      set_tests_properties(xxdecompiler_python_py27_protected_snapshots PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    endif()
endif()
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_release_guards_27
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_guards.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/release-guards-27")
    set_tests_properties(xxdecompiler_python_release_guards_27 PROPERTIES TIMEOUT 120 LABELS "python;compile-only;py27")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/py27.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/py27defs.cmake")

# A separate 3.14 gate keeps legacy fixture inventories immutable.
set(XXDECOMPILER_PYTHON314 "$ENV{XXDECOMPILER_PYTHON314}" CACHE FILEPATH "CPython 3.14 compile-only oracle")
if(XXDECOMPILER_PYTHON314)
    add_test(NAME xxdecompiler_python_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_314.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/py314")
    set_tests_properties(xxdecompiler_python_314 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;3.14")
    add_test(NAME xxdecompiler_python_release_guards_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_release_guards.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/release-guards-314")
    set_tests_properties(xxdecompiler_python_release_guards_314 PROPERTIES TIMEOUT 120 LABELS "python;compile-only;3.14")
    add_test(NAME xxdecompiler_python_compare_mutations_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_code.py"
        --work-dir "${CMAKE_CURRENT_BINARY_DIR}/mutations-314")
    set_tests_properties(xxdecompiler_python_compare_mutations_314 PROPERTIES TIMEOUT 300 LABELS "python;compile-only;3.14")
    # Round 2: with via LOAD_SPECIAL, class __annotate__, all/any/tuple fast paths, counterexamples.
    add_test(NAME xxdecompiler_python_314_round2
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_314_round2.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/py314b")
    set_tests_properties(xxdecompiler_python_314_round2 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;3.14")
    add_test(NAME xxdecompiler_python_314_round3
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_314_round3.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/py314c")
    set_tests_properties(xxdecompiler_python_314_round3 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;3.14")
    add_test(NAME xxdecompiler_python_i4_review_314
        COMMAND "${XXDECOMPILER_PYTHON314}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_i4_review.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/i4-review-314")
    set_tests_properties(xxdecompiler_python_i4_review_314 PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof;3.14")
endif()

add_executable(xxdecompiler_python_314_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_314.c")
target_include_directories(xxdecompiler_python_314_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_314_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_314_unit COMMAND xxdecompiler_python_314_tests)

# Hand-built review witnesses, separate from compiler fixture snapshots.
set(_review_interpreters ${XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS} ${XXDECOMPILER_PYTHON_INTERPRETERS}
    ${XXDECOMPILER_PYTHON27} ${XXDECOMPILER_PYTHON314})
list(REMOVE_DUPLICATES _review_interpreters)
foreach(_review_python IN LISTS _review_interpreters)
    if(_review_python STREQUAL "${XXDECOMPILER_PYTHON27}")
        set(_review_discovery_flags -E -s -B)
    else()
        set(_review_discovery_flags -I -B)
    endif()
    execute_process(COMMAND "${_review_python}" ${_review_discovery_flags} -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _review_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_review_tag MATCHES "^(27|36|37|38|39|311|314)$")
        if(_review_tag STREQUAL "27")
            set(_review_flags -E -s -B)
        else()
            set(_review_flags -I -B)
        endif()
        add_test(NAME xxdecompiler_python_review_gaps_${_review_tag}
            COMMAND "${_review_python}" ${_review_flags} "${CMAKE_CURRENT_SOURCE_DIR}/test_review_gaps.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/review-gaps-${_review_tag}")
        set_tests_properties(xxdecompiler_python_review_gaps_${_review_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
    # I4fix: dictionary-unpack clones, dotted-import binding, signature key
    # order and bounded duplicate-constant validation on every release.
    if(_review_tag MATCHES "^(27|36|37|38|39|310|311|312|313|314)$")
        if(_review_tag STREQUAL "27")
            set(_review_flags -E -s -B)
        else()
            set(_review_flags -I -B)
        endif()
        add_test(NAME xxdecompiler_python_i4fix_review_${_review_tag}
            COMMAND "${_review_python}" ${_review_flags} "${CMAKE_CURRENT_SOURCE_DIR}/test_i4fix_review.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/i4fix-review-${_review_tag}")
        set_tests_properties(xxdecompiler_python_i4fix_review_${_review_tag}
            PROPERTIES TIMEOUT 180 LABELS "python;compile-only;proof")
    endif()
endforeach()
# K27: damaged-pyc regressions; stored triggering bytes, the interpreter only runs the test script.
include("${CMAKE_CURRENT_SOURCE_DIR}/i5_review.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k44.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k50.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k56.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k63.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k64.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k46.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i6.cmake")
if(Python3_EXECUTABLE)
    add_test(NAME xxdecompiler_python_damaged_inputs
        COMMAND "${Python3_EXECUTABLE}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_damaged_inputs.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/damaged-inputs")
    set_tests_properties(xxdecompiler_python_damaged_inputs PROPERTIES TIMEOUT 300 LABELS "python;compile-only")
endif()

add_executable(xxdecompiler_python_protected_flow_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_protected_flow.c")
target_include_directories(xxdecompiler_python_protected_flow_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_protected_flow_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_protected_flow_unit COMMAND xxdecompiler_python_protected_flow_tests)

add_executable(xxdecompiler_python_i4_review_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_i4_review.c")
target_include_directories(xxdecompiler_python_i4_review_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_i4_review_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_i4_review_unit COMMAND xxdecompiler_python_i4_review_tests)

# K43: compile-only 2.7 scalar history and source spelling proofs.
if(XXDECOMPILER_PYTHON27)
    add_test(NAME xxdecompiler_python_py27_leftovers
        COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/test_py27_leftovers.py"
        --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>" --work "${CMAKE_CURRENT_BINARY_DIR}/py27-leftovers")
    set_tests_properties(xxdecompiler_python_py27_leftovers PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27;proof")
    if(XXDECOMPILER_PY27_CONSOLE)
        add_test(NAME xxdecompiler_python_py27_leftover_snapshots
            COMMAND "${XXDECOMPILER_PYTHON27}" -E -s -B "${CMAKE_CURRENT_SOURCE_DIR}/make_py27_fixtures.py"
            --root "${CMAKE_CURRENT_SOURCE_DIR}/k43" --check --console "${XXDECOMPILER_PY27_CONSOLE}"
            --work "${CMAKE_CURRENT_BINARY_DIR}/py27-leftover-snapshots")
        set_tests_properties(xxdecompiler_python_py27_leftover_snapshots PROPERTIES TIMEOUT 180 LABELS "python;compile-only;py27")
    endif()
endif()

add_executable(xxdecompiler_python_protected_loops_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_protected_loops.c")
target_include_directories(xxdecompiler_python_protected_loops_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_protected_loops_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_protected_loops_unit COMMAND xxdecompiler_python_protected_loops_tests)
add_executable(xxdecompiler_python_open_spans_tests "${CMAKE_CURRENT_SOURCE_DIR}/../test_python_open_spans.c")
target_include_directories(xxdecompiler_python_open_spans_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(xxdecompiler_python_open_spans_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
add_test(NAME xxdecompiler_python_open_spans_unit COMMAND xxdecompiler_python_open_spans_tests)
include("${CMAKE_CURRENT_SOURCE_DIR}/k52.cmake")

include("${CMAKE_CURRENT_SOURCE_DIR}/k49.cmake")

include(k55.cmake)
include(k62.cmake)
include(k73.cmake)
include("${CMAKE_CURRENT_SOURCE_DIR}/k54.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r1.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r3.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r4.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r5.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k59.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k58.cmake")

include("${CMAKE_CURRENT_SOURCE_DIR}/k60.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k61.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i8.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k67.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k68.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k72.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k76.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k66.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r6.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k69.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k74.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i11.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i11b.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r8.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k77.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k79.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k81.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k71.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i10.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k80.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r9_harness.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/r9.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/i13.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k83.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/f1.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k86.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k85.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k91.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k95.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k94.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k97.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k98.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k100.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/k101.cmake")
