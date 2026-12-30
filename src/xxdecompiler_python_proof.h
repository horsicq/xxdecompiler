/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_PROOF_H
#define XDC_PYTHON_PROOF_H
#include "xxdecompiler_python_source.h"
/* Conditions that a structured claim needs and that earlier recovery proofs
 * took for granted because the installed compilers always satisfy them.
 * Hand-built or obfuscated bytecode does not. Each check refuses with a
 * named reason; none of them recovers anything new. */

/* Whole-code facts, checked before recovery (release-specific rules):
 * - a lambda keeps None in constant slot zero;
 * - an uninterruptible backward jump is the send-loop edge (3.11, 3.12 and
 *   code without exception entries except a proven async-for else exit)
 *   and never a for-loop latch, and an
 *   interruptible one never closes a send loop;
 * - every instruction that can call user code while a handled exception is
 *   live (PUSH_EXC_INFO up to POP_EXCEPT) has an exception entry. */
bool py_proof_code(py_source *, py_code *);
/* Header of the async for whose else jumps back to the break continuation. */
uint32_t py_async_else_header(const py_code *, uint32_t tail);
/* A None test cannot consume a truth conversion erased by source recovery. */
bool py_proof_test(const py_code *, uint32_t);
/* Admission for all recovery entry points, including retries and annotations.
 * A damaged ancestor cannot lend an independently trusted creation site. */
bool py_input_proof(py_source *, py_code *);
/* A local cell needs a surviving local binding and a captured child scope. */
bool py_proof_cells(py_source *, py_code *);
/* A short-circuit anchor "(const or callee)" or "(const and callee)" folds
 * to the callee only for None and for a string in constant slot zero. */
bool py_proof_anchor(py_source *, const py_code *);
/* Parameter names of a printed signature are pairwise distinct. The budget
 * is the caller's work counter. */
bool py_proof_parameters(py_source *, const py_code *, size_t *budget);
/* Every instruction of an exceptional finally copy [dispatch, unwind) keeps
 * the unwind entry the compiler gives it: target unwind with lasti at the
 * body depth plus one, or a nested region inside the copy. Only the
 * instructions the compiler itself leaves out may stay outside the table.
 * Returns 1, 0 (not proven) or -1 (work). */
int py_proof_cleanup_coverage(py_source *, const py_code *, uint32_t dispatch, uint32_t unwind, uint32_t depth);
/* A class body that reads a name through its closure must not bind, delete,
 * annotate or declare that name: the printed bare name would compile to a
 * namespace lookup. */
bool py_proof_class_bindings(py_source *, py_code *);
/* A lambda, generator expression or comprehension cannot declare a global.
 * Its global lookups keep their meaning only when no emitted enclosing
 * function binds the name, or the nearest printed def declares it. */
bool py_proof_implicit_globals(py_source *, size_t index);
/* Emit the global declarations that the implicit children of a printed def
 * need (see py_proof_implicit_globals). */
bool py_proof_descendant_globals(py_source *, xdc_writer *, py_code *);
#endif
