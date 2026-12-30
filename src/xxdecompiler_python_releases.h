/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_RELEASES_H
#define XDC_PYTHON_RELEASES_H
#include "xxdecompiler_python_source.h"
bool py314_class_namespace(py_source *, const py_code *, uint32_t slot);
#define PY_RELEASE_SPLIT 2048u
#define PY_LEGACY_LOOP 4096u
#define PY314_FAST_PATH 16384u /* 3.14 all/any/tuple fast-path machinery (with PY_GEN_SKIP) */
_Static_assert((PY314_FAST_PATH & (PY_RELEASE_SPLIT | PY_LEGACY_LOOP | PY_ASYNC_FOR | PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP
    | PY_STOP | PY_COND | PY_JUMP | PY_POP | PY_BOOL | PY_METHOD | PY_NULL | PY_INPLACE)) == 0, "3.14 fast-path flag overlaps");
_Static_assert(((PY_RELEASE_SPLIT | PY_LEGACY_LOOP)
    & (PY_ASYNC_FOR | PY_GEN_SKIP | PY_GEN_EXPR | PY_SETUP | PY_STOP | PY_COND | PY_JUMP | PY_POP
        | PY_BOOL | PY_METHOD | PY_NULL | PY_INPLACE)) == 0, "release and protocol flags overlap");
bool py_legacy_loops(py_norm *, xdc_arena *, size_t *, xxdecompiler_unit_code_result *);
bool py_legacy_protected_loops(py_norm *, xdc_arena *, size_t *, xxdecompiler_unit_code_result *);
/* -1 refuses a protocol, 0 uses the common table, 1 maps a release operation. */
int py_release_map(const xxbyte_python_code_view *, py_op *, xxdecompiler_unit_code_result *);
bool py_release_pair(const py_op *);
int py314_map(const xxbyte_python_code_view *, py_op *, xxdecompiler_unit_code_result *);
int py_classdict_expr(py_source *, py_code *, const py_op *, py_expr **, size_t *);
int py314_expr(py_source *, py_code *, const py_op *, py_expr **, size_t *);
bool py314_annotations(py_source *, py_expr *, py_expr *, unsigned);
int py314_type_scope_expression(py_source *, py_code *, size_t, unsigned);
bool py314_except_type(py_source *, xdc_writer *, py_expr *, bool, unsigned);
bool py314_late_constant(py_source *, py_code *, uint32_t);
uint32_t py314_small_index(py_source *, py_code *, uint32_t);
uint32_t py314_negation_operand(py_source *, py_code *, xxbyte_python_object);
bool py314_negative(py_source *, xxbyte_python_object);
bool py314_set_negation_zero(py_source *, py_code *, size_t, xxbyte_python_object);
bool py314_none_slot(py_source *, py_code *, uint32_t);
bool py314_same_value(py_source *, xxbyte_python_object, xxbyte_python_object, unsigned);
uint32_t py314_pool_find(py_source *, py_code *, xxbyte_python_object);
bool py314_contains_value(py_source *, xxbyte_python_object, xxbyte_python_object, unsigned);
bool py314_borrow_check(py_source *, py_code *, bool);
/* 3.14 context-manager protocol (xxdecompiler_python_with314.c). */
bool py314_fold_with(const xxbyte_python_code_view *, py_norm *, xdc_arena *, xxdecompiler_unit_code_result *);
bool py314_with_fused(const py_op *);
bool py314_with_effect(const py_op *, xxbyte_python_stack_info *);
uint32_t py314_with_exit_arg(const py_code *);
unsigned py314_with_swaps(const py_code *, uint32_t, uint32_t);
unsigned py314_with_pops(const py_code *);
/* 3.14 class-level deferred annotations (xxdecompiler_python_annotate314.c). */
bool py314_class_annotations(py_source *, py_code *, size_t, unsigned);
/* 3.14 all/any/tuple fast paths (xxdecompiler_python_fast314.c). py314_fast_call
 * returns 0 for other calls, the builtin index for a proven one, -1 when the
 * printed spelling would gain a fast path the bytecode does not have. */
bool py314_fast_paths(py_source *, py_code *);
int py314_fast_call(py_source *, const py_code *, const py_expr *);
bool py314_return_tails(py_source *, py_code *);
void py314_match_shared_return(py_source *, py_code *);
int py314_slice(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_release_scope(py_source *, py_code *);
bool py_release_annotations(py_source *, py_expr *);
const char *py_legacy_site_qualname(py_source *, py_code *);
bool py_legacy_handler_stacksize(const xxbyte_python_code_view *, const py_norm *, xdc_arena *);
bool py_legacy_handler_literals(py_source *, py_code *);
bool py_release_qualname(py_source *, py_code *, py_expr **, size_t *, xxbyte_python_object *);
bool py_release_call(py_source *, py_code *, const py_op *, py_expr **, size_t *, py_expr **);
/* -1 refuses a shape, 0 is unhandled, 1 consumes the operation. */
int py_release_expr(py_source *, py_code *, const py_op *, py_expr **, size_t *);
bool py_release_print_template(py_source *, xdc_writer *, py_expr *, unsigned);
bool py_legacy_string(py_source *, xdc_writer *, xxbyte_python_object);
#endif
