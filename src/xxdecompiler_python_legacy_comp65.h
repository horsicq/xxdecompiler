/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_LEGACY_COMP65_H
#define XXDECOMPILER_PYTHON_LEGACY_COMP65_H
#include "xxdecompiler_python_source.h"
/* K65: list, set and dict comprehension children of an opaque 3.6-3.9 parent.
 * The body is recovered by the ordinary comprehension proof (with shared
 * admission); only the raw creation site is proved in the parent, and the
 * outer iterable stays an explicit opaque placeholder. */
bool py_legacy_comp65_prepare(py_source *);
/* The K57 raw creation-site proof (LOAD_CONST code, LOAD_CONST qualname,
 * MAKE_FUNCTION, closure tuple), shared with the comprehension path. */
bool py_legacy_creation_site(py_source *, const py_code *);
/* A detached 3.6-3.9 call through a plain LOAD_ATTR whose compiler spelling
 * does not depend on enclosing scope facts: every 3.6 attribute call, and
 * 3.7-3.9 keyword or expanded calls (which never use LOAD_METHOD). */
bool py_legacy_comp65_attribute_call(const py_code *, const py_expr *);
/* The qualified-name separator below a scope: CPython adds ".<locals>" only
 * below a function or lambda, never below a class body or a comprehension
 * or generator-expression scope (compiler_set_qualname). */
const char *py_legacy_comp65_separator(py_source *, const py_code *);
/* A 3.6-3.9 three-value assignment rotation (ROT_THREE; ROT_TWO before the
 * stores): 1 starts the proven parallel assignment, 0 leaves the operation to
 * the ordinary rotation, -1 refuses (reason set). */
int py_legacy_comp65_rotation(py_source *, py_code *, const py_op *, py_expr **, size_t);
/* A 3.6-3.9 two-value rotation (ROT_TWO before two stores): two constants
 * have no tuple spelling (CPython folds such a display before its ROT_TWO
 * rewrite), and the stores must follow first-use table order. True refuses
 * with a reason. */
bool py_legacy_comp65_constant_pair(py_source *, py_code *, const py_op *, const py_expr *, const py_expr *);
/* The first statement of a 3.6-3.9 module or class body is its docstring:
 * a string constant whose raw creation is the leading LOAD_CONST and
 * STORE_NAME __doc__. It is a binding, not a dropped constant statement. */
bool py_legacy_comp65_docstring(py_source *, const py_code *, const py_stmt *);
/* Every constant slot of a 3.6-3.9 comprehension child is loaded by its
 * body; false refuses (reason set). */
bool py_legacy_comp65_pool(py_source *, const py_code *);
/* Printer guard for a 3.6-3.9 constant expression statement: true when it
 * has a compiler statement spelling (a proven docstring); false refuses. */
bool py_legacy_comp65_expression(py_source *, py_code *, const py_stmt *);
/* R6: true when an unloaded 3.6 constant slot is the operand of a peephole fold.
 */
bool py_legacy_comp65_fold_operand(py_source *, const py_code *, uint32_t);
#endif
