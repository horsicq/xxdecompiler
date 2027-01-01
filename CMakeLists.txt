cmake_minimum_required(VERSION 3.20)
project(xxdecompiler VERSION 0.3.0 DESCRIPTION "Pure C bytecode and native opcode decompiler" LANGUAGES C)
include(GNUInstallDirs)
set(_xxdc_top_level OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(_xxdc_top_level ON)
endif()
option(XXDECOMPILER_ENABLE_DEX "Build DEX to Java backend" ON)
option(XXDECOMPILER_ENABLE_DOTNET "Build CIL to C# backend" ON)
option(XXDECOMPILER_ENABLE_JAVA "Build JVM to Java backend" ${_xxdc_top_level})
option(XXDECOMPILER_ENABLE_PYTHON "Build CPython to Python backend" ${_xxdc_top_level})
option(XXDECOMPILER_ENABLE_SCRIPTS "Build VB/Lua/LuaJIT/NSIS/PascalScript/Ruby/AVM2 backends" ${_xxdc_top_level})
option(XXDECOMPILER_ENABLE_MACHINES "Build WASM/eBPF/EVM/EBC backends" ${_xxdc_top_level})
option(XXDECOMPILER_ENABLE_X86 "Build x86 opcode to pseudo-C backend (requires XXDECOMPILER_ENABLE_ARM)" ${_xxdc_top_level})
option(XXDECOMPILER_ENABLE_ARM "Build ARM opcode to pseudo-C backend (requires XXDECOMPILER_ENABLE_X86)" ${_xxdc_top_level})
option(XXDECOMPILER_BUILD_CLI "Build the multi-family console tool" ${_xxdc_top_level})
# Enable tests by default only for standalone builds that include the test framework.
set(_xxdc_tests_default OFF)
if(_xxdc_top_level AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_framework.c")
    set(_xxdc_tests_default ON)
endif()
option(XXDECOMPILER_BUILD_TESTS "Build decompiler regression tests" ${_xxdc_tests_default})
set(XXDECOMPILER_PYTHON_LEGACY_INTERPRETERS "" CACHE STRING "CPython 3.6-3.9 executables for compile-only legacy gates")
set(XXDECOMPILER_PYTHON_INTERPRETERS "" CACHE STRING "CPython executables (;-list) for Python verification and upstream corpora")
option(XXDECOMPILER_INSTALL "Install the static library and package" ${_xxdc_top_level})
set(XXDECOMPILER_XXBYTE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xxbyte" CACHE PATH "xxbyte source directory")
set(XXDECOMPILER_XXFCLIB_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xxfclib" CACHE PATH "xxfclib source directory")
set(XXDECOMPILER_CDISASM_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../cdisasm" CACHE PATH "cdisasm source directory")
if(NOT XXDECOMPILER_ENABLE_DEX AND NOT XXDECOMPILER_ENABLE_DOTNET AND NOT XXDECOMPILER_ENABLE_JAVA
    AND NOT XXDECOMPILER_ENABLE_PYTHON AND NOT XXDECOMPILER_ENABLE_SCRIPTS AND NOT XXDECOMPILER_ENABLE_MACHINES
    AND NOT XXDECOMPILER_ENABLE_X86 AND NOT XXDECOMPILER_ENABLE_ARM)
    message(FATAL_ERROR "Enable at least one decompiler backend")
endif()
# The native source API uses helpers from both backends. Bytecode builds need neither.
if(XXDECOMPILER_ENABLE_X86 AND NOT XXDECOMPILER_ENABLE_ARM)
    message(FATAL_ERROR "XXDECOMPILER_ENABLE_X86 requires XXDECOMPILER_ENABLE_ARM=ON")
elseif(XXDECOMPILER_ENABLE_ARM AND NOT XXDECOMPILER_ENABLE_X86)
    message(FATAL_ERROR "XXDECOMPILER_ENABLE_ARM requires XXDECOMPILER_ENABLE_X86=ON")
endif()
if(NOT TARGET xxfclib::xxfclib)
    # Keep dependency defaults local to this directory. The parent may
    # already have selected a profile through a normal or cache variable.
    if(NOT DEFINED XXFC_BUILD_PROFILE)
        if((XXDECOMPILER_ENABLE_DEX AND XXDECOMPILER_ENABLE_DOTNET) OR
            XXDECOMPILER_ENABLE_JAVA OR XXDECOMPILER_ENABLE_PYTHON OR XXDECOMPILER_ENABLE_SCRIPTS OR XXDECOMPILER_ENABLE_MACHINES
            OR XXDECOMPILER_ENABLE_X86 OR XXDECOMPILER_ENABLE_ARM)
            set(XXFC_BUILD_PROFILE bytecode)
        elseif(XXDECOMPILER_ENABLE_DEX)
            set(XXFC_BUILD_PROFILE apk_emul)
        else()
            set(XXFC_BUILD_PROFILE dotnet_emul)
        endif()
    endif()
    # The full profile adds cdisasm first. Its default build only includes x86.
    if(XXFC_BUILD_PROFILE STREQUAL "full" AND XXDECOMPILER_ENABLE_ARM AND NOT DEFINED XXFC_CDISASM_ENABLE_ARM)
        set(XXFC_CDISASM_ENABLE_ARM ON)
    endif()
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${XXDECOMPILER_XXFCLIB_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/xxfclib")
endif()
function(_xxdc_add_cdisasm)
    set(BUILD_TESTING OFF)
    set(CDISASM_BUILD_SHARED_LIBS OFF)
    set(CDISASM_BUILD_EXAMPLES OFF)
    set(CDISASM_BUILD_FUZZERS OFF)
    set(CDISASM_VERIFY_GENERATED OFF)
    set(USE_ARCH_X86 ${XXDECOMPILER_ENABLE_X86})
    set(USE_ARCH_ARM ${XXDECOMPILER_ENABLE_ARM})
    set(USE_DISASM_FORMAT ON)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    add_subdirectory("${XXDECOMPILER_CDISASM_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/cdisasm")
endfunction()
if(XXDECOMPILER_ENABLE_X86 OR XXDECOMPILER_ENABLE_ARM)
    if(NOT TARGET cdisasm::cdisasm)
        _xxdc_add_cdisasm()
    endif()
    foreach(_arch X86 ARM)
        string(TOLOWER "${_arch}" _lower_arch)
        if(XXDECOMPILER_ENABLE_${_arch} AND NOT TARGET cdisasm::cdisasm_${_lower_arch})
            message(FATAL_ERROR "xxdecompiler ${_arch} needs cdisasm with ${_arch} enabled")
        endif()
    endforeach()
endif()
if(NOT TARGET xxbyte::xxbyte)
    set(XXBYTE_FAMILIES "")
    if(XXDECOMPILER_ENABLE_DEX)
        list(APPEND XXBYTE_FAMILIES DEX)
    endif()
    if(XXDECOMPILER_ENABLE_DOTNET)
        list(APPEND XXBYTE_FAMILIES DOTNET)
    endif()
    if(XXDECOMPILER_ENABLE_JAVA)
        list(APPEND XXBYTE_FAMILIES JAVA)
    endif()
    if(XXDECOMPILER_ENABLE_PYTHON)
        list(APPEND XXBYTE_FAMILIES PYTHON)
    endif()
    if(XXDECOMPILER_ENABLE_SCRIPTS)
        list(APPEND XXBYTE_FAMILIES VB LUA LUAJIT NSIS IFPS YARV AVM2)
    endif()
    if(XXDECOMPILER_ENABLE_MACHINES)
        list(APPEND XXBYTE_FAMILIES WASM EBPF EVM EBC)
    endif()
    if(NOT XXBYTE_FAMILIES)
        # The shared bytecode naming/validation API needs one decoder compiled.
        set(XXBYTE_FAMILIES DOTNET)
    endif()
    if(NOT DEFINED XXBYTE_BUILD_CLI)
        set(XXBYTE_BUILD_CLI OFF)
    endif()
    if(NOT DEFINED XXBYTE_BUILD_TESTS)
        set(XXBYTE_BUILD_TESTS OFF)
    endif()
    if(NOT DEFINED XXBYTE_INSTALL)
        set(XXBYTE_INSTALL ${XXDECOMPILER_INSTALL})
    endif()
    add_subdirectory("${XXDECOMPILER_XXBYTE_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/_deps/xxbyte")
endif()
add_library(xxdecompiler STATIC src/xxdecompiler.c src/xxdecompiler_mode.c src/xxdecompiler_input.c src/xxdecompiler_pseudoc.c src/xxdecompiler_source.c src/xxdecompiler_source_cpp.c src/xxdecompiler_eh.c src/xxdecompiler_eh_flat.c src/xxdecompiler_assembly.c src/xxdecompiler_prototypes.c src/xxdecompiler_call_arguments.c src/xxdecompiler_format_wrapper.c src/xxdecompiler_variadic_body.c
    src/xxdecompiler_cpp_tree.c src/xxdecompiler_cpp_facts.c src/xxdecompiler_cpp_lift.c src/xxdecompiler_cpp_library.c src/xxdecompiler_cpp_eh.c src/xxdecompiler_cpp_print.c src/xxdecompiler_cpp_text.c
    src/xxdecompiler_arena.c src/xxdecompiler_writer.c src/xxdecompiler_graph.c
    src/xxdecompiler_python_policy.c
    src/xxdecompiler_x64_runner.c
    src/xxdecompiler_pseudoc_ir.c
    src/xxdecompiler_pseudoc_graph.c
    src/xxdecompiler_pseudoc_ast.c
    src/xxdecompiler_pseudoc_flow.c
    src/xxdecompiler_pseudoc_demand.c
    src/xxdecompiler_pseudoc_loops.c
    src/xxdecompiler_pseudoc_print.c
    src/xxdecompiler_pseudoc_rawprint.c
    src/xxdecompiler_pseudoc_float_literal.c
    src/xxdecompiler_pseudoc_fp_unsigned.c
    src/xxdecompiler_pseudoc_fp_return.c
    src/xxdecompiler_pseudoc_fp_coalesce.c
    src/xxdecompiler_pseudoc_parameter_coalesce.c
    src/xxdecompiler_pseudoc_jumptable.c
    src/xxdecompiler_pseudoc_intrinsic.c
    src/xxdecompiler_pseudoc_names.c
    src/xxdecompiler_pseudoc_memory.c
    src/xxdecompiler_pseudoc_stack.c
    src/xxdecompiler_pseudoc_private.c
    src/xxdecompiler_pseudoc_summary.c
    src/xxdecompiler_pseudoc_returns.c
    src/xxdecompiler_pseudoc_readonly.c
    src/xxdecompiler_pseudoc_signature.c
    src/xxdecompiler_pseudoc_narrow.c
    src/xxdecompiler_pseudoc_types.c
    src/xxdecompiler_pseudoc_abi.c
    src/xxdecompiler_types.c
    src/xxdecompiler_pseudoc_named_values.c
    src/xxdecompiler_pseudoc_x86_cache.c
    src/xxdecompiler_pseudoc_values.c)
add_library(xxdecompiler::xxdecompiler ALIAS xxdecompiler)
if(XXDECOMPILER_ENABLE_X86)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_x86.c src/xxdecompiler_pseudoc_x64.c src/xxdecompiler_pseudoc_x64_calls.c src/xxdecompiler_pseudoc_x86_callee.c src/xxdecompiler_pseudoc_x86_watcom.c src/xxdecompiler_pseudoc_x86_real.c
        src/xxdecompiler_pseudoc_x86_handler.c src/xxdecompiler_pseudoc_x64_vector.c
        src/xxdecompiler_pseudoc_m68k.c src/xxdecompiler_source_m68k.c src/xxdecompiler_pseudoc_i8080.c src/xxdecompiler_source_i8080.c
        src/xxdecompiler_pseudoc_avr.c src/xxdecompiler_source_avr.c
        src/xxdecompiler_pseudoc_z80sdcc.c src/xxdecompiler_source_z80sdcc.c
        src/xxdecompiler_pseudoc_m65cc.c src/xxdecompiler_source_m65cc.c
        src/xxdecompiler_pseudoc_s51.c src/xxdecompiler_source_s51.c)
    target_link_libraries(xxdecompiler PRIVATE cdisasm::cdisasm_x86)
endif()
if(UNIX AND NOT APPLE)
    target_link_libraries(xxdecompiler PRIVATE m)
endif()
if(XXDECOMPILER_ENABLE_ARM)
    # MSVC 19.44 x64 hits C1001 in risc_walk with /O2 /Ob2. Limit
    # automatic inlining to explicitly inline functions in this file only.
    if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION EQUAL 1944
       AND CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "x64"
       AND CMAKE_C_FLAGS_RELEASE MATCHES "[/-]Ob2")
        set_property(SOURCE src/xxdecompiler_pseudoc_risc_callee.c APPEND PROPERTY
                     COMPILE_OPTIONS "$<$<CONFIG:Release>:/Ob1>")
    endif()
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_arm.c src/xxdecompiler_pseudoc_risc_callee.c src/xxdecompiler_pseudoc_arm64.c src/xxdecompiler_pseudoc_arm64_calls.c src/xxdecompiler_pseudoc_arm32.c src/xxdecompiler_pseudoc_arm32_calls.c src/xxdecompiler_pseudoc_arm32_code.c src/xxdecompiler_pseudoc_arm32_c.c)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_pseudoc_risc.c src/xxdecompiler_pseudoc_riscv.c src/xxdecompiler_pseudoc_mips.c src/xxdecompiler_pseudoc_ppc.c src/xxdecompiler_pseudoc_sparc.c)
    target_link_libraries(xxdecompiler PRIVATE cdisasm::cdisasm_arm)
endif()
if(XXDECOMPILER_ENABLE_DEX)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_dex.c)
endif()
if(XXDECOMPILER_ENABLE_DOTNET)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_cil.c)
endif()
if(XXDECOMPILER_ENABLE_JAVA)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_jvm.c src/xxdecompiler_jvm_input.c)
endif()
if(XXDECOMPILER_ENABLE_PYTHON)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k58.c src/xxdecompiler_python_k58.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k70.c src/xxdecompiler_python_k70.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k66.c src/xxdecompiler_python_k66.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_r6.c src/xxdecompiler_python_r6.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k69.c src/xxdecompiler_python_k69.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k74.c src/xxdecompiler_python_k74.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_r8.c src/xxdecompiler_python_r8.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_r9.c src/xxdecompiler_python_r9.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k77.c src/xxdecompiler_python_k77.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_k81.c src/xxdecompiler_python_k81.h)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_python.c src/xxdecompiler_python_input.c
        src/xxdecompiler_python_validate.c src/xxdecompiler_python_unit.c
        src/xxdecompiler_python_norm.c src/xxdecompiler_python_cfg.c src/xxdecompiler_python_flow.c
        src/xxdecompiler_python_regions.c src/xxdecompiler_python_scopes.c src/xxdecompiler_python_defs.c src/xxdecompiler_python_print.c
        src/xxdecompiler_python_static_attributes.c src/xxdecompiler_python_static_attributes.h
        src/xxdecompiler_python_precedence.c
        src/xxdecompiler_python_syntax.c
        src/xxdecompiler_python_print_tidy.c
        src/xxdecompiler_python_releases.c src/xxdecompiler_python_314.c src/xxdecompiler_python_borrow314.c src/xxdecompiler_python_legacy_loops.c
        src/xxdecompiler_python_with314.c src/xxdecompiler_python_annotate314.c src/xxdecompiler_python_fast314.c
        src/xxdecompiler_python_module314.c
        src/xxdecompiler_python_lines314.c
        src/xxdecompiler_python_fold314.c
        src/xxdecompiler_python_with_loop314.c
        src/xxdecompiler_python_loops314.c src/xxdecompiler_python_positions314.c
        src/xxdecompiler_python_signature314.c
        src/xxdecompiler_python_review314.c
        src/xxdecompiler_python_flow314.c
        src/xxdecompiler_python_values314.c
        src/xxdecompiler_python_decision314.c
        src/xxdecompiler_python_while_or314.c
        src/xxdecompiler_python_read_lines314.c
        src/xxdecompiler_python_anchor314.c
        src/xxdecompiler_python_parts.c
        src/xxdecompiler_python_legacy_proof.c
        src/xxdecompiler_python_legacy_scope.c src/xxdecompiler_python_legacy_blocks.c
        src/xxdecompiler_python_legacy_string.c
        src/xxdecompiler_python_match.c src/xxdecompiler_python_types.c src/xxdecompiler_python_star.c
        src/xxdecompiler_python_tail.c
        src/xxdecompiler_python_branches.c
        src/xxdecompiler_python_skeleton.c
        src/xxdecompiler_python_clones.c
        src/xxdecompiler_python_k42_shapes.c
        src/xxdecompiler_python_k48.c
        src/xxdecompiler_python_k53.c
        src/xxdecompiler_python_r4.c
        src/xxdecompiler_python_review_legacy.c
        src/xxdecompiler_python_k59.c
        src/xxdecompiler_python_k59_control.c
        src/xxdecompiler_python_k67.c src/xxdecompiler_python_k67.h
        src/xxdecompiler_python_k71.c src/xxdecompiler_python_k71.h
        src/xxdecompiler_python_k71_tail.c
        src/xxdecompiler_python_k59_folds.c
        src/xxdecompiler_python_k68.c
        src/xxdecompiler_python_k68.h
        src/xxdecompiler_python_k68_folds.c
        src/xxdecompiler_python_k68_pool.c
        src/xxdecompiler_python_k72.c src/xxdecompiler_python_k72.h
        src/xxdecompiler_python_k76.c src/xxdecompiler_python_k76.h
        src/xxdecompiler_python_k78.c src/xxdecompiler_python_k78.h
        src/xxdecompiler_python_k80.c src/xxdecompiler_python_k80.h
        src/xxdecompiler_python_k79.c src/xxdecompiler_python_k79.h
        src/xxdecompiler_python_k83.c src/xxdecompiler_python_k83.h
        src/xxdecompiler_python_k82.c src/xxdecompiler_python_k82.h
        src/xxdecompiler_python_k84.c src/xxdecompiler_python_k84.h
        src/xxdecompiler_python_f1.c src/xxdecompiler_python_f1.h
        src/xxdecompiler_python_k87.c src/xxdecompiler_python_k87.h
        src/xxdecompiler_python_k89.c src/xxdecompiler_python_k89.h
        src/xxdecompiler_python_k91.c src/xxdecompiler_python_k91.h src/xxdecompiler_python_k91_folds.c
        src/xxdecompiler_python_k86.c src/xxdecompiler_python_k86.h
        src/xxdecompiler_python_k85.c src/xxdecompiler_python_k85.h src/xxdecompiler_python_k85_succ.c
        src/xxdecompiler_python_k92.c src/xxdecompiler_python_k92.h
        src/xxdecompiler_python_k93.c src/xxdecompiler_python_k93.h
        src/xxdecompiler_python_k95.c src/xxdecompiler_python_k95.h
        src/xxdecompiler_python_k94.c src/xxdecompiler_python_k94.h
        src/xxdecompiler_python_k96.c src/xxdecompiler_python_k96.h
        src/xxdecompiler_python_k97.c src/xxdecompiler_python_k97.h
        src/xxdecompiler_python_k98.c src/xxdecompiler_python_k98.h
        src/xxdecompiler_python_k99.c src/xxdecompiler_python_k99.h
        src/xxdecompiler_python_k100.c src/xxdecompiler_python_k100.h
        src/xxdecompiler_python_k101.c src/xxdecompiler_python_k101.h
        src/xxdecompiler_python_plain.c src/xxdecompiler_python_proof.c
        src/xxdecompiler_python_loadable.c src/xxdecompiler_python_damaged.c
        src/xxdecompiler_python_values.c
        src/xxdecompiler_python_gen.c
        src/xxdecompiler_python_gen_tail.c
        src/xxdecompiler_python_legacy_protocols.c
        src/xxdecompiler_python_legacy_assert.c
        src/xxdecompiler_python_legacy_positions.c
        src/xxdecompiler_python_cleanup.c
        src/xxdecompiler_python_cleanup.h
        src/xxdecompiler_python_pending.c
        src/xxdecompiler_python_legacy_cleanup.c
        src/xxdecompiler_python_legacy_cleanup.h
        src/xxdecompiler_python_legacy_handlers.c
        src/xxdecompiler_python_legacy_handlers.h
        src/xxdecompiler_python_legacy_epilogues.c src/xxdecompiler_python_legacy_epilogues.h
        src/xxdecompiler_python_legacy_else64.c src/xxdecompiler_python_legacy_else64.h
        src/xxdecompiler_python_legacy_exits56.c src/xxdecompiler_python_legacy_exits56.h
        src/xxdecompiler_python_legacy_provenance.c src/xxdecompiler_python_legacy_provenance.h
        src/xxdecompiler_python_legacy_dead_handlers.c src/xxdecompiler_python_legacy_protected.c src/xxdecompiler_python_legacy_protected.h
        src/xxdecompiler_python_source.c src/xxdecompiler_python_comp.c src/xxdecompiler_python_exc.c src/xxdecompiler_python_pending_handler.c
        src/xxdecompiler_python_shapes.c src/xxdecompiler_python_pool_index.c
        src/xxdecompiler_python_import_prefix.c src/xxdecompiler_python_print_transaction.c
        src/xxdecompiler_python_comp_tail.c src/xxdecompiler_python_namespace.c
        src/xxdecompiler_python_exception_tail.c
        src/xxdecompiler_python_exception_tail_graph.c
        src/xxdecompiler_python_py27_source.c
    src/xxdecompiler_python_py27_exc.inc
        src/xxdecompiler_python_py27_defs.inc src/xxdecompiler_python_py27_comp.inc
        src/xxdecompiler_python_py27_history.inc
        src/xxdecompiler_python_tail_k33.c src/xxdecompiler_python_def_layout.c
        src/xxdecompiler_python_compose.c
        src/xxdecompiler_python_protected.c src/xxdecompiler_python_protected.h
        src/xxdecompiler_python_protected_loops.c src/xxdecompiler_python_protected_loops.h
        src/xxdecompiler_python_open_spans.c src/xxdecompiler_python_open_spans.h
        src/xxdecompiler_python_k52.c src/xxdecompiler_python_k52.h
        src/xxdecompiler_python_table_proof.c src/xxdecompiler_python_table_proof.h
        src/xxdecompiler_python_protected_flow.c src/xxdecompiler_python_protected_flow.h
        src/xxdecompiler_python_edge_proof.c
        src/xxdecompiler_python_comp_filters.c
    src/xxdecompiler_python_assert_literal.c
    src/xxdecompiler_python_pool_keys.c
    src/xxdecompiler_python_allocation.c
    src/xxdecompiler_python_tables.c
    src/xxdecompiler_python_table_shapes.c
    src/xxdecompiler_python_history.c
        src/xxdecompiler_python_legacy_history.c src/xxdecompiler_python_legacy_placement.c src/xxdecompiler_python_fold36.c src/xxdecompiler_python_legacy_latch.c src/xxdecompiler_python_legacy_defaults.c src/xxdecompiler_python_legacy_while.c src/xxdecompiler_python_k75.c
        src/xxdecompiler_python_legacy_tests.c
        src/xxdecompiler_python_legacy_control.c
        src/xxdecompiler_python_legacy_creation.c
        src/xxdecompiler_python_legacy_branches57.c
        src/xxdecompiler_python_legacy_comp65.c
    src/xxdecompiler_python_history55.c
    src/xxdecompiler_python_history62.c
    src/xxdecompiler_python_history62.h
        src/xxdecompiler_python_shortcircuit.c
        src/xxdecompiler_python_exit_provenance.c
        src/xxdecompiler_python_loop_history.c
        src/xxdecompiler_python_cleanup_graph.c
        src/xxdecompiler_python_detached.c
        src/xxdecompiler_python_selection.c
        src/xxdecompiler_python_binding.c src/xxdecompiler_python_detached_history.c
        src/xxdecompiler_python_creation.c src/xxdecompiler_python_creation_expr.c
        src/xxdecompiler_python_binding_provenance.c
        src/xxdecompiler_python_binding_preserved.c
        src/xxdecompiler_python_archive.c src/xxdecompiler_python_presentation.c src/xxdecompiler_python_directory.c)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/python_py27.cmake")
    # Dependency sources remain read-only. Compile only the additional readers
    # absent from xxfclib's bytecode profile; ZIP/deflate are already selected.
    if(XXFC_BUILD_PROFILE STREQUAL "bytecode")
        target_sources(xxdecompiler PRIVATE
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/formats/executable/pyz/xx_pyz.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/formats/executable/pyinstaller_one_executable/xx_pyinstaller_one_executable.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/deflate/xx_zlib_stream.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/adler32/xx_adler32.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/adler32/platforms/xx_adler32_sse2.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/adler32/platforms/xx_adler32_avx2.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/adler32/platforms/xx_adler32_neon.c"
            "${XXDECOMPILER_XXFCLIB_SOURCE_DIR}/src/algo/adler32/platforms/xx_adler32_arm_dotprod.c")
    endif()
endif()
if(XXDECOMPILER_ENABLE_SCRIPTS)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_scripts.c)
endif()
if(XXDECOMPILER_ENABLE_MACHINES)
    target_sources(xxdecompiler PRIVATE src/xxdecompiler_machines.c)
endif()
target_include_directories(xxdecompiler PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(xxdecompiler PUBLIC c_std_11)
set_target_properties(xxdecompiler PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(xxdecompiler PUBLIC
    XXDECOMPILER_ENABLE_DEX=$<BOOL:${XXDECOMPILER_ENABLE_DEX}>
    XXDECOMPILER_ENABLE_DOTNET=$<BOOL:${XXDECOMPILER_ENABLE_DOTNET}>
    XXDECOMPILER_ENABLE_JAVA=$<BOOL:${XXDECOMPILER_ENABLE_JAVA}>
    XXDECOMPILER_ENABLE_PYTHON=$<BOOL:${XXDECOMPILER_ENABLE_PYTHON}>
    XXDECOMPILER_ENABLE_SCRIPTS=$<BOOL:${XXDECOMPILER_ENABLE_SCRIPTS}>
    XXDECOMPILER_ENABLE_MACHINES=$<BOOL:${XXDECOMPILER_ENABLE_MACHINES}>
    XXDECOMPILER_ENABLE_X86=$<BOOL:${XXDECOMPILER_ENABLE_X86}>
    XXDECOMPILER_ENABLE_ARM=$<BOOL:${XXDECOMPILER_ENABLE_ARM}>)
target_link_libraries(xxdecompiler PRIVATE xxbyte::xxbyte xxfclib::xxfclib)
# Test builds only: fill fresh arena storage with nonzero bytes (CR8 P1).
option(XXDECOMPILER_ARENA_DEBUG_FILL "Fill new arena allocations with 0xA5 to expose unwritten fields" OFF)
if(XXDECOMPILER_ARENA_DEBUG_FILL)
    target_compile_definitions(xxdecompiler PRIVATE XDC_ARENA_DEBUG_FILL=1)
endif()
if(MSVC)
    target_compile_options(xxdecompiler PRIVATE /W4)
    target_compile_definitions(xxdecompiler PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    # Omitted trailing fields of the descriptor tables are intentionally zero.
    target_compile_options(xxdecompiler PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
    if(MINGW AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
        # Use the C99 snprintf provided and format-checked by the MinGW
        # headers. GCC's additional MSVCRT builtin rejects %zu.
        target_compile_definitions(xxdecompiler PRIVATE __USE_MINGW_ANSI_STDIO=1)
        target_compile_options(xxdecompiler PRIVATE -fno-builtin-snprintf)
    endif()
endif()
option(XXDECOMPILER_WARNINGS_AS_ERRORS "Treat warnings in the decompiler library as errors" OFF)
if(XXDECOMPILER_WARNINGS_AS_ERRORS)
    if(MSVC)
        target_compile_options(xxdecompiler PRIVATE /WX)
    else()
        target_compile_options(xxdecompiler PRIVATE -Werror)
    endif()
endif()
if(XXDECOMPILER_BUILD_CLI)
    add_executable(xxdecompile tools/xxdecompile.c)
    target_link_libraries(xxdecompile PRIVATE xxdecompiler::xxdecompiler)
    if(WIN32)
        # Native expression recovery is recursive. Match the CXDecompiler CLI.
        target_link_options(xxdecompile PRIVATE $<IF:$<BOOL:${MSVC}>,/STACK:67108864,-Wl$<COMMA>--stack$<COMMA>67108864>)
    endif()
    if(MSVC)
        target_compile_definitions(xxdecompile PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(xxdecompile PRIVATE /W4)
    endif()
endif()
if(XXDECOMPILER_BUILD_TESTS)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_framework.c")
        message(FATAL_ERROR "XXDECOMPILER_BUILD_TESTS is ON but tests/ is absent from this checkout")
    endif()
    include(CTest)
    if(XXDECOMPILER_ENABLE_DEX)
        add_executable(xxdecompiler_example examples/decompile.c)
        target_link_libraries(xxdecompiler_example PRIVATE xxdecompiler::xxdecompiler)
        add_test(NAME xxdecompiler_example COMMAND xxdecompiler_example)
        set_tests_properties(xxdecompiler_example PROPERTIES PASS_REGULAR_EXPRESSION "public static int seven")
    endif()
    if(_xxdc_top_level AND NOT CMAKE_CROSSCOMPILING)
        add_test(NAME xxdecompiler_embedded_defaults COMMAND "${CMAKE_CTEST_COMMAND}"
            --build-and-test "${CMAKE_CURRENT_SOURCE_DIR}/tests/embedded" "${CMAKE_CURRENT_BINARY_DIR}/embedded"
            --build-generator "${CMAKE_GENERATOR}" --build-config "$<CONFIG>"
            --build-generator-platform "${CMAKE_GENERATOR_PLATFORM}" --build-generator-toolset "${CMAKE_GENERATOR_TOOLSET}"
            --build-noclean --build-options "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_AR=${CMAKE_AR}"
            "-DXXDECOMPILER_WARNINGS_AS_ERRORS=${XXDECOMPILER_WARNINGS_AS_ERRORS}"
            --test-command app)
        function(_xxdc_test_native_requirement enabled missing)
            set(test_name xxdecompiler_requires_${missing})
            add_test(NAME ${test_name} COMMAND "${CMAKE_COMMAND}"
                -S "${CMAKE_CURRENT_SOURCE_DIR}" -B "${CMAKE_CURRENT_BINARY_DIR}/${test_name}"
                -G "${CMAKE_GENERATOR}" "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
                -DXXDECOMPILER_BUILD_TESTS=OFF -DXXDECOMPILER_ENABLE_${enabled}=ON -DXXDECOMPILER_ENABLE_${missing}=OFF)
            set_tests_properties(${test_name} PROPERTIES PASS_REGULAR_EXPRESSION
                "CMake Error.*XXDECOMPILER_ENABLE_${enabled} requires XXDECOMPILER_ENABLE_${missing}=ON")
        endfunction()
        _xxdc_test_native_requirement(X86 ARM)
        _xxdc_test_native_requirement(ARM X86)
    endif()
    if(XXDECOMPILER_ENABLE_PYTHON)
        add_executable(xxdecompiler_python_legacy_driver tests/python_legacy_driver.c)
        target_link_libraries(xxdecompiler_python_legacy_driver PRIVATE xxdecompiler::xxdecompiler)
        add_executable(xxdecompiler_python_archive_driver tests/python_archive_driver.c)
        target_link_libraries(xxdecompiler_python_archive_driver PRIVATE xxdecompiler::xxdecompiler)
        if(MSVC)
            target_compile_definitions(xxdecompiler_python_archive_driver PRIVATE _CRT_SECURE_NO_WARNINGS)
        endif()
        add_executable(xxdecompiler_python_source_driver tests/python_source_driver.c)
        target_link_libraries(xxdecompiler_python_source_driver PRIVATE xxdecompiler::xxdecompiler)
        add_executable(xxdecompiler_python_release_norm_tests tests/test_python_release_norm.c)
        target_include_directories(xxdecompiler_python_release_norm_tests PRIVATE src)
        target_link_libraries(xxdecompiler_python_release_norm_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
        add_test(NAME xxdecompiler_python_release_norm COMMAND xxdecompiler_python_release_norm_tests)
        add_executable(xxdecompiler_python_pipeline_tests tests/test_python_pipeline.c)
        target_include_directories(xxdecompiler_python_pipeline_tests PRIVATE src)
        target_link_libraries(xxdecompiler_python_pipeline_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
        add_executable(xxdecompiler_python_exception_flow_tests tests/test_python_exception_flow.c)
        target_include_directories(xxdecompiler_python_exception_flow_tests PRIVATE src)
        target_link_libraries(xxdecompiler_python_exception_flow_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
        add_test(NAME xxdecompiler_python_exception_flow COMMAND xxdecompiler_python_exception_flow_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py310/p6/alias_return.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py311/p6/alias_return.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py312/p6/alias_return.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py313/p6/alias_return.pyc")
        add_test(NAME xxdecompiler_python_pipeline COMMAND xxdecompiler_python_pipeline_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py312/calls/method.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py312/assignments/augmented.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py312/loops/for.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py312/exceptions/except.pyc")
        add_executable(xxdecompiler_framework_tests tests/test_framework.c)
        target_include_directories(xxdecompiler_framework_tests PRIVATE src)
        target_link_libraries(xxdecompiler_framework_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
        add_test(NAME xxdecompiler_framework COMMAND xxdecompiler_framework_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/fixtures/compiled/py313/definitions/parameters.pyc"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/Properties.dll")
    endif()
    if(XXDECOMPILER_ENABLE_DOTNET)
        add_executable(xxdecompiler_property_tests tests/test_properties.c)
        if(MINGW)
            target_link_options(xxdecompiler_property_tests PRIVATE -municode)
        endif()
        target_link_libraries(xxdecompiler_property_tests PRIVATE xxdecompiler::xxdecompiler xxfclib::xxfclib)
        add_test(NAME xxdecompiler_properties COMMAND xxdecompiler_property_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/Properties.dll"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/PropertyPointers.dll")
    endif()
    if(XXDECOMPILER_ENABLE_X86 OR XXDECOMPILER_ENABLE_ARM)
        add_executable(xxdecompiler_native_tests tests/test_native.c)
        target_link_libraries(xxdecompiler_native_tests PRIVATE xxdecompiler::xxdecompiler)
        if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
            # With /Od the native tests exceed the default 1 MiB stack reserve.
            target_link_options(xxdecompiler_native_tests PRIVATE /STACK:8388608)
        endif()
        add_test(NAME xxdecompiler_native COMMAND xxdecompiler_native_tests)
    endif()
    if(XXDECOMPILER_ENABLE_X86)
        # DISPLAY register inputs are printed from the x64 variable layout; the
        # test builds the graph directly with the private headers.
        add_executable(xxdecompiler_register_input_tests tests/test_register_inputs.c)
        target_include_directories(xxdecompiler_register_input_tests PRIVATE src)
        target_link_libraries(xxdecompiler_register_input_tests PRIVATE xxdecompiler::xxdecompiler)
        add_test(NAME xxdecompiler_register_inputs COMMAND xxdecompiler_register_input_tests)
    endif()
    if(XXDECOMPILER_BUILD_CLI)
        add_test(NAME xxdecompiler_families COMMAND "${CMAKE_COMMAND}"
            "-DXXDECOMPILE=$<TARGET_FILE:xxdecompile>" "-DNATIVE=${XXDECOMPILER_ENABLE_X86}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli_families.cmake")
        if(XXDECOMPILER_ENABLE_X86)
            find_package(Python3 COMPONENTS Interpreter QUIET)
            if(Python3_Interpreter_FOUND)
                add_test(NAME xxdecompiler_cli_stack COMMAND "${Python3_EXECUTABLE}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_stack.py"
                    $<TARGET_FILE:xxdecompile> ${CMAKE_CROSSCOMPILING_EMULATOR})
            endif()
        endif()
        if(XXDECOMPILER_ENABLE_DOTNET)
            add_test(NAME xxdecompiler_cli_syntax COMMAND "${CMAKE_COMMAND}"
                "-DXXDECOMPILE=$<TARGET_FILE:xxdecompile>"
                "-DFIXTURE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/Properties.dll"
                "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli-syntax-tests"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli_syntax.cmake")
        endif()
    endif()
    if(XXDECOMPILER_ENABLE_JAVA)
        add_executable(xxdecompiler_jvm_tests tests/test_jvm.c)
        target_link_libraries(xxdecompiler_jvm_tests PRIVATE xxdecompiler::xxdecompiler)
        add_test(NAME xxdecompiler_jvm COMMAND xxdecompiler_jvm_tests)
        find_package(Java COMPONENTS Development Runtime QUIET)
        if(Java_JAVAC_EXECUTABLE AND Java_JAVA_EXECUTABLE)
            add_test(NAME xxdecompiler_jvm_roundtrip COMMAND ${CMAKE_COMMAND}
                "-DGENERATOR=$<TARGET_FILE:xxdecompiler_jvm_tests>"
                "-DJAVAC=${Java_JAVAC_EXECUTABLE}" "-DJAVA=${Java_JAVA_EXECUTABLE}"
                "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-jvm"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_jvm.cmake")
        endif()
    endif()
    if(XXDECOMPILER_ENABLE_SCRIPTS)
        add_executable(xxdecompiler_script_tests tests/test_scripts.c)
        target_link_libraries(xxdecompiler_script_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
        add_test(NAME xxdecompiler_scripts COMMAND xxdecompiler_script_tests)
        find_program(XXDECOMPILER_LUA NAMES lua lua54 lua53 luajit)
        find_program(XXDECOMPILER_RUBY NAMES ruby ruby.exe)
        foreach(_language Lua Ruby)
            string(TOUPPER "${_language}" _runtime_key)
            if(XXDECOMPILER_${_runtime_key})
                add_test(NAME xxdecompiler_${_language}_roundtrip COMMAND ${CMAKE_COMMAND}
                    "-DGENERATOR=$<TARGET_FILE:xxdecompiler_script_tests>" "-DLANGUAGE=${_language}"
                    "-DRUNTIME=${XXDECOMPILER_${_runtime_key}}"
                    "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-${_language}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_generated_script.cmake")
            endif()
        endforeach()
        find_program(XXDECOMPILER_VBC NAMES vbc.exe vbc HINTS
            "C:/Windows/Microsoft.NET/Framework64/v4.0.30319"
            "C:/Windows/Microsoft.NET/Framework/v4.0.30319")
        if(XXDECOMPILER_VBC AND WIN32)
            add_test(NAME xxdecompiler_vb_roundtrip COMMAND ${CMAKE_COMMAND}
                "-DGENERATOR=$<TARGET_FILE:xxdecompiler_script_tests>"
                "-DCOMPILER=${XXDECOMPILER_VBC}"
                "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-vb"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_generated_vb.cmake")
        endif()
        set(XXDECOMPILER_LUPA_TOOLS "${CMAKE_CURRENT_BINARY_DIR}/validation-python" CACHE PATH "Optional Python prefix containing Lupa validation runtimes")
        find_package(Python3 COMPONENTS Interpreter QUIET)
        set(XXDECOMPILER_LUPA_PYTHON "${Python3_EXECUTABLE}" CACHE FILEPATH "Python interpreter matching the optional Lupa wheel")
        if(EXISTS "${XXDECOMPILER_LUPA_PYTHON}" AND EXISTS "${XXDECOMPILER_LUPA_TOOLS}/lupa/__init__.py")
            foreach(_module lua54 luajit21)
                add_test(NAME xxdecompiler_${_module}_roundtrip COMMAND "${XXDECOMPILER_LUPA_PYTHON}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_generated_lua.py"
                    --generator "$<TARGET_FILE:xxdecompiler_script_tests>"
                    --tool-path "${XXDECOMPILER_LUPA_TOOLS}"
                    --output-dir "${CMAKE_CURRENT_BINARY_DIR}/generated-${_module}"
                    --module "${_module}")
            endforeach()
        endif()
    endif()
    if(XXDECOMPILER_ENABLE_MACHINES)
        add_executable(xxdecompiler_machine_tests tests/test_machines.c)
        target_link_libraries(xxdecompiler_machine_tests PRIVATE xxdecompiler::xxdecompiler)
        if(MSVC)
            target_compile_definitions(xxdecompiler_machine_tests PRIVATE _CRT_SECURE_NO_WARNINGS)
        endif()
        add_test(NAME xxdecompiler_machines COMMAND xxdecompiler_machine_tests)
        add_test(NAME xxdecompiler_c_roundtrip COMMAND ${CMAKE_COMMAND}
            "-DGENERATOR=$<TARGET_FILE:xxdecompiler_machine_tests>"
            "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-c"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_machines.cmake")
        set(XXDECOMPILER_NODE_TOOLS "${CMAKE_CURRENT_BINARY_DIR}/validation-tools" CACHE PATH "Optional npm prefix containing solc and @ethereumjs/evm validation tools")
        find_program(XXDECOMPILER_NODE NAMES node node.exe)
        if(XXDECOMPILER_NODE AND EXISTS "${XXDECOMPILER_NODE_TOOLS}/node_modules/solc/package.json"
            AND EXISTS "${XXDECOMPILER_NODE_TOOLS}/node_modules/@ethereumjs/evm/package.json")
            add_test(NAME xxdecompiler_solidity_roundtrip COMMAND "${XXDECOMPILER_NODE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/solidity_roundtrip.cjs"
                "$<TARGET_FILE:xxdecompiler_machine_tests>" "${CMAKE_CURRENT_BINARY_DIR}/generated-solidity"
                "${XXDECOMPILER_NODE_TOOLS}")
        endif()
    endif()
    if(XXDECOMPILER_ENABLE_PYTHON)
        add_subdirectory(tests/python)
        add_executable(xxdecompiler_python_tests tests/test_python.c)
        target_link_libraries(xxdecompiler_python_tests PRIVATE xxdecompiler::xxdecompiler)
        add_test(NAME xxdecompiler_python COMMAND xxdecompiler_python_tests)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(Python3_Interpreter_FOUND)
            add_test(NAME xxdecompiler_python_unit_boundaries COMMAND "${Python3_EXECUTABLE}" -I -B
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/test_unit_framework.py"
                --driver "$<TARGET_FILE:xxdecompiler_python_legacy_driver>"
                --work "${CMAKE_CURRENT_BINARY_DIR}/unit-boundaries")
            add_test(NAME xxdecompiler_python_roundtrip COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/python_roundtrip.py"
                "$<TARGET_FILE:xxdecompiler_python_tests>" "${CMAKE_CURRENT_BINARY_DIR}/generated-python")
        endif()
        set(XXDECOMPILER_PYTHON_EXTRA "" CACHE FILEPATH "Optional second CPython interpreter")
        if(NOT XXDECOMPILER_PYTHON_EXTRA)
            message(STATUS "Skipping extra Python roundtrip (XXDECOMPILER_PYTHON_EXTRA is empty)")
        elseif(NOT EXISTS "${XXDECOMPILER_PYTHON_EXTRA}")
            message(WARNING "Skipping missing XXDECOMPILER_PYTHON_EXTRA: ${XXDECOMPILER_PYTHON_EXTRA}")
        else()
            add_test(NAME xxdecompiler_python_extra_roundtrip COMMAND "${XXDECOMPILER_PYTHON_EXTRA}"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/python_roundtrip.py"
                "$<TARGET_FILE:xxdecompiler_python_tests>" "${CMAKE_CURRENT_BINARY_DIR}/generated-python-extra")
        endif()
    endif()
    add_executable(xxdecompiler_cpp_text_tests tests/test_cpp_text.c)
    target_link_libraries(xxdecompiler_cpp_text_tests PRIVATE xxdecompiler::xxdecompiler)
    add_test(NAME xxdecompiler_cpp_text COMMAND xxdecompiler_cpp_text_tests)
    add_executable(xxdecompiler_tests tests/test_decompiler.c)
    target_link_libraries(xxdecompiler_tests PRIVATE xxdecompiler::xxdecompiler)
    add_test(NAME xxdecompiler_core COMMAND xxdecompiler_tests)
    if(XXDECOMPILER_ENABLE_X86)
        add_executable(xxdecompiler_c_text_tests tests/test_c_text.c)
        target_link_libraries(xxdecompiler_c_text_tests PRIVATE xxdecompiler::xxdecompiler)
        if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" AND CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
            # With /Od the C text tests exceed the default 1 MiB stack reserve.
            target_link_options(xxdecompiler_c_text_tests PRIVATE /STACK:8388608)
        endif()
        add_test(NAME xxdecompiler_c_text COMMAND xxdecompiler_c_text_tests)
    endif()
    add_executable(xxdecompiler_prototype_tests tests/test_prototypes.c)
    target_link_libraries(xxdecompiler_prototype_tests PRIVATE xxdecompiler::xxdecompiler)
    add_test(NAME xxdecompiler_prototypes COMMAND xxdecompiler_prototype_tests)
    add_executable(xxdecompiler_mode_tests tests/test_modes.c)
    target_link_libraries(xxdecompiler_mode_tests PRIVATE xxdecompiler::xxdecompiler xxbyte::xxbyte)
    if(MSVC)
        target_compile_definitions(xxdecompiler_mode_tests PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_executable(xxdecompiler_throw_tests tests/test_cpp_throw.c)
    target_link_libraries(xxdecompiler_throw_tests PRIVATE xxdecompiler::xxdecompiler)
    add_test(NAME xxdecompiler_cpp_throw COMMAND xxdecompiler_throw_tests)
    add_test(NAME xxdecompiler_modes COMMAND xxdecompiler_mode_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/bindings/compiled/py310/import_name.pyc"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/python/bindings/compiled/py313/import_name.pyc"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ModeFixture.class"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/Properties.dll")
    if(XXDECOMPILER_ENABLE_DEX OR XXDECOMPILER_ENABLE_DOTNET)
        add_executable(xxdecompiler_file_tests tests/test_files.c)
        target_link_libraries(xxdecompiler_file_tests PRIVATE xxdecompiler::xxdecompiler)
        add_test(NAME xxdecompiler_invalid_file COMMAND xxdecompiler_file_tests)
        set(XXDECOMPILER_TEST_EXAMPLE "" CACHE FILEPATH "Optional example APK fixture")
        set(XXDECOMPILER_TEST_OXYGEN "" CACHE FILEPATH "Optional Oxygen APK fixture")
        set(XXDECOMPILER_TEST_DEX "" CACHE FILEPATH "Optional standalone Oxygen DEX fixture")
        set(XXDECOMPILER_TEST_MANAGED "" CACHE FILEPATH "Optional ManagedSample fixture")
        set(XXDECOMPILER_TEST_MSBUILD "" CACHE FILEPATH "Optional MSBuild fixture")
        set(_fixtures "")
        if(XXDECOMPILER_ENABLE_DEX)
            foreach(_ext dex apk)
                add_test(NAME xxdecompiler_fixture_${_ext} COMMAND xxdecompiler_file_tests
                    --seven "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/Seven.${_ext}")
            endforeach()
            list(APPEND _fixtures EXAMPLE OXYGEN DEX)
        endif()
        if(XXDECOMPILER_ENABLE_DOTNET)
            list(APPEND _fixtures MANAGED MSBUILD)
        endif()
        foreach(_fixture IN LISTS _fixtures)
            if(NOT XXDECOMPILER_TEST_${_fixture})
                message(STATUS "Skipping optional fixture XXDECOMPILER_TEST_${_fixture} (empty)")
            elseif(NOT EXISTS "${XXDECOMPILER_TEST_${_fixture}}")
                message(WARNING "Skipping missing XXDECOMPILER_TEST_${_fixture}: ${XXDECOMPILER_TEST_${_fixture}}")
            else()
                string(TOLOWER "${_fixture}" _fixture_lower)
                add_test(NAME xxdecompiler_file_${_fixture_lower} COMMAND xxdecompiler_file_tests
                    "--${_fixture_lower}" "${XXDECOMPILER_TEST_${_fixture}}")
            endif()
        endforeach()
        if(XXDECOMPILER_ENABLE_DOTNET AND XXDECOMPILER_TEST_MANAGED AND EXISTS "${XXDECOMPILER_TEST_MANAGED}")
            add_test(NAME xxdecompiler_pe_header_priority COMMAND xxdecompiler_file_tests
                --pe-crlf "${XXDECOMPILER_TEST_MANAGED}" "${CMAKE_CURRENT_BINARY_DIR}/managed-crlf.exe")
        endif()
    endif()
    find_package(Java COMPONENTS Development Runtime QUIET)
    if(XXDECOMPILER_ENABLE_DEX AND Java_JAVAC_EXECUTABLE AND Java_JAVA_EXECUTABLE)
        add_test(NAME xxdecompiler_java_roundtrip COMMAND ${CMAKE_COMMAND}
            "-DGENERATOR=$<TARGET_FILE:xxdecompiler_tests>" -DLANGUAGE=Java
            "-DCOMPILER=${Java_JAVAC_EXECUTABLE}" "-DRUNTIME=${Java_JAVA_EXECUTABLE}"
            "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-java"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_generated.cmake")
    endif()
    find_program(XXDECOMPILER_CSC NAMES csc.exe csc HINTS
        "C:/Windows/Microsoft.NET/Framework64/v4.0.30319"
        "C:/Windows/Microsoft.NET/Framework/v4.0.30319")
    if(XXDECOMPILER_ENABLE_DOTNET AND XXDECOMPILER_CSC)
        add_test(NAME xxdecompiler_auto_properties COMMAND ${CMAKE_COMMAND}
            "-DTESTER=$<TARGET_FILE:xxdecompiler_property_tests>" "-DCOMPILER=${XXDECOMPILER_CSC}"
            "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-properties"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_properties.cmake")
    endif()
    if(XXDECOMPILER_ENABLE_DOTNET AND XXDECOMPILER_CSC AND WIN32)
        add_test(NAME xxdecompiler_csharp_roundtrip COMMAND ${CMAKE_COMMAND}
            "-DGENERATOR=$<TARGET_FILE:xxdecompiler_tests>" -DLANGUAGE=CSharp
            "-DCOMPILER=${XXDECOMPILER_CSC}"
            "-DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/generated-csharp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/compile_generated.cmake")
    endif()
endif()
if(XXDECOMPILER_INSTALL)
install(TARGETS xxdecompiler ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/xxdecompiler DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES README.md LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xxdecompiler)
foreach(_doc IN ITEMS docs/BUILD.md docs/python.md)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_doc}")
        install(FILES "${_doc}" DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/xxdecompiler/docs)
    else()
        message(STATUS "xxdecompiler: skipping optional document ${_doc} (file missing)")
    endif()
endforeach()
include(CMakePackageConfigHelpers)
set(XXDECOMPILER_CONFIG_DEX 0)
set(XXDECOMPILER_CONFIG_DOTNET 0)
foreach(_backend JAVA PYTHON SCRIPTS MACHINES X86 ARM)
    set(XXDECOMPILER_CONFIG_${_backend} 0)
    if(XXDECOMPILER_ENABLE_${_backend})
        set(XXDECOMPILER_CONFIG_${_backend} 1)
    endif()
endforeach()
if(XXDECOMPILER_ENABLE_DEX)
    set(XXDECOMPILER_CONFIG_DEX 1)
endif()
if(XXDECOMPILER_ENABLE_DOTNET)
    set(XXDECOMPILER_CONFIG_DOTNET 1)
endif()
configure_package_config_file(cmake/xxdecompilerConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/xxdecompilerConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/xxdecompiler)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/xxdecompilerConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/xxdecompilerConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/xxdecompilerConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/xxdecompiler)
if(XXDECOMPILER_BUILD_CLI)
    install(TARGETS xxdecompile RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
endif()

option(XXDECOMPILER_BUILD_PRIVATE_TESTS "Build private fixture and native source tests" OFF)
if(XXDECOMPILER_BUILD_PRIVATE_TESTS)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/private_tests/CMakeLists.txt")
        message(FATAL_ERROR "XXDECOMPILER_BUILD_PRIVATE_TESTS is ON but private_tests/CMakeLists.txt is missing. "
            "Configure with -DXXDECOMPILER_BUILD_PRIVATE_TESTS=OFF to build without the private tests.")
    endif()
    enable_testing()
    add_subdirectory(private_tests)
endif()
