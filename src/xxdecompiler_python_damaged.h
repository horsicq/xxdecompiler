/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_DAMAGED_H
#define XDC_PYTHON_DAMAGED_H
#include "xxdecompiler_python_source.h"
/* Per-code facts of compiler output, checked once before recovery on every
 * release: a lambda keeps None in constant slot zero; a def statement (not a
 * 3.12+ type parameter evaluator) keeps its docstring or None there; local,
 * cell and free names are distinct; the code does not fall off its end.
 * Refuses with a named reason. */
bool py_damaged_code(py_source *, py_code *);
/* 3.10 MAKE_FUNCTION qualified name of code child created in code parent:
 * the short name at module level and for a class body, else the parent's
 * qualified name plus "." (class) or ".<locals>." (function) plus the name.
 * 3.11 to 3.13 co_qualname is checked for the whole unit
 * (xdc_python_compiler_headers). */
bool py_damaged_qualname(py_source *, size_t parent, size_t child, const char *qualname);
/* A printed signature states the whole creation site: every annotation key
 * names a printed parameter or "return" (none for a lambda), every
 * keyword-only default names a keyword-only parameter, keys do not repeat,
 * and the argument counts are consistent. */
bool py_damaged_signature(py_source *, py_expr *fn, bool lambda);
/* An imported module name: dot-separated identifiers, or empty for a
 * relative import (level > 0). */
bool py_damaged_dotted(const char *text, uint32_t level);
/* An import statement states its whole creation: module names are dotted
 * identifiers (empty only for a relative import), bound names are
 * identifiers, and the IMPORT_NAME from-list is None for "import a.b" and
 * exactly the tuple of printed names (or ("*",)) for a from-import. */
bool py_damaged_import(py_source *, const py_stmt *);
/* Compiler evaluation rank of the annotation ("return" included) or, with
 * keyword_only, the keyword-only default of a printed parameter; SIZE_MAX
 * when the name is no such parameter, is ambiguous or print work ran out. */
size_t py_damaged_parameter_rank(py_source *, py_code *, const char *name, bool keyword_only);
/* The last raw instruction returns, raises, re-raises or jumps unconditionally. */
bool py_damaged_end(py_source *, py_code *);
/* 3.11 to 3.13: one RESUME with oparg 0 ends the prologue; later ones
 * follow yields and awaits. */
bool py_damaged_resume(py_source *, py_code *);
/* 3.12 and 3.13: a plain LOAD_FAST in the entry block names a parameter or
 * a local stored before it (the compiler emits LOAD_FAST_CHECK otherwise). */
bool py_damaged_entry_locals(py_source *, py_code *);
/* No constant repeats in co_consts (3.10+; 3.6 to 3.9 allow the kinds their
 * peephole optimizers duplicate). Bounded work; undecided means false. */
bool py_damaged_constants(py_source *, py_code *);
/* EXTENDED_ARG never precedes an opcode without argument; from 3.10 its
 * leading byte is never zero. */
bool py_damaged_extended_args(py_source *, py_code *);
/* 3.9 to 3.13: no BUILD_LIST/BUILD_SET of three or more loaded constants. */
bool py_damaged_constant_displays(py_source *, py_code *);
/* A printed def/class binds the code's own co_name (or its mangled private
 * form). */
bool py_damaged_def_name(py_source *, const char *target, const py_expr *e);
#endif
