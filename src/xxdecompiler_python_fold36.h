/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_FOLD36_H
#define XDC_PYTHON_FOLD36_H
#include "xxdecompiler_python_source.h"
/* CPython 3.6 scalar constant-folding history (K40).
 *
 * The 3.6 code generator allocates the operands of `-1`, `24 * 3600` or
 * `(-1, 2)` in source order. Its peephole pass then folds the operation and
 * appends every result, intermediate ones included and without sharing, to
 * the end of co_consts in instruction order. The operands stay in the table.
 * A loaded folded constant is therefore the last slot of a contiguous group
 * of appended results, and the groups follow each other in load order.
 *
 * py_fold36_prepare finds the first appended slot and rebuilds, for every
 * load of an appended constant, an expression over the earlier (source)
 * constants whose results are exactly that group. Only exactly defined
 * operations are replayed: 64-bit integer arithmetic with overflow refusal,
 * IEEE double + - * /, str/bytes concatenation and repetition, and tuple
 * displays. Each replayed value is compared with the stored slot by kind and
 * bits, so a rebuilt expression always evaluates to the constant it replaces.
 * The operands must then satisfy the same first-use order as ordinary loads;
 * the scope-order proof and the strict comparator remain the final judges.
 * Nothing is rebuilt when the table has no such history or does not parse:
 * the established `constant first-use order` fallback is kept. */
bool py_fold36_prepare(py_source *, py_code *);
/* The expression a LOAD_CONST of `object` at pc pushes: the rebuilt history
 * or the plain constant. NULL at an allocation limit. */
py_expr *py_fold36_constant(py_source *, size_t index, uint32_t pc, xxbyte_python_object object);
/* True when the code object has a rebuilt history. The histories live beside
 * py_source.codes, not in py_code: the recursive range recovery keeps many
 * code-sized locals and its frame must not grow. */
bool py_fold36_active(const py_source *, const py_code *);
/* Code bytes the folded load at pc occupied before the peephole pass, beyond
 * the load itself (an upper bound); 0 for any other instruction. */
uint32_t py_fold36_extra(const py_source *, const py_code *, uint32_t pc);
/* True for a slot at or above the first appended one of a rebuilt history. */
bool py_fold36_appended(const py_source *, const py_code *, uint32_t slot);
/* Appended result slots are owned by their group, not by first-use order. */
void py_fold36_seed(const py_source *, const py_code *, uint8_t *seen);
/* Pool preflight of a folded load: its operands are used in source order.
 * 1: handled, 0: not a folded load, -1: refused with a reason. */
int py_fold36_pool(py_source *, py_code *, uint32_t pc, uint8_t *seen);
#endif
