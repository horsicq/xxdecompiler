/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K94_H
#define XXDECOMPILER_PYTHON_K94_H
#include "xxdecompiler_python_source.h"
/* K94: CPython 3.14 unverified objects of real compiled code. All hooks return
 * at once on every other release. */

/* K94: zero-argument super().attr recovers the hidden LOAD_DEREF __class__ and
 * the first-parameter load as part of the call: their instructions are owned
 * by the call expression (the dropped operand nodes are not in the tree). */
void py_k94_super_owners(py_code *, const py_expr *cls, const py_expr *self, const py_expr *call);
/* K94: a 3.14 top-tested while in code with an exception table: every
 * exception entry over the loop belongs to a try region that starts and is
 * protected inside the body (or to its handler cleanup), and no other entry
 * targets the loop (entries elsewhere, such as an inlined comprehension
 * before the loop, are independent of it), and no unconditional jump leaves
 * the loop for a small exit block (the compiler copies those) and every
 * NOT_TAKEN has the raw protection of the branch before it and of the next
 * operation (normalized ranges alias it), and no conditional branch aims at
 * an unconditional jump (the compiler threads those). Charges the
 * shared work budget per entry, region and jump. */
bool py_k94_loop_tries(py_source *, const py_code *, uint32_t first, uint32_t body, uint32_t latch, uint32_t exit);
/* K94: jump j from outside a 3.14 loop into its body is the continuation of
 * an out-of-line handler of a try statement of that body: its target is the
 * end of that try's protected suite, before the latch. */
bool py_k94_loop_entry(const py_code *, uint32_t body, uint32_t latch, uint32_t j, uint32_t target);
/* K94: third 3.14 line plan, after a borrow deviation: an unfused
 * STORE_FAST; LOAD_FAST pair of one expression (for example the restore of an
 * inlined comprehension and the next display element) lies on two lines; the
 * loaded name is printed on a line of its own. Tried once per code object; true
 * when a layout changed (the borrow model then decides every flag). */
bool py_k94_store_lines(py_source *, py_code *);
/* K94 (borrow model): the cut of a try statement's hidden end label applies
 * to the fallthrough out of its suite. When the suite's last own instruction
 * before i is a return/raise (only compiler loop exits such as END_FOR/POP_ITER
 * lie between) and no jump of the suite enters behind it, i is not that
 * fallthrough: no cut. */
bool py_k94_no_fallthrough(const py_code *, uint32_t first, uint32_t i);
/* K94: a 3.14 generator expression with one loop and one filter whose loop
 * target store and first filter read are unfused (operands below 16): the
 * filter is on another line. Sets gen_filter_lines (each clause printed on a
 * line of its own) before the single-line borrow model runs. */
bool py_k94_gen_lines(py_source *, py_code *);
/* K94: the single-line borrow model gives that target store its own group. */
void py_k94_gen_groups(const py_code *, uint32_t *group, size_t n);
/* K94 (borrow model): an operation whose node the printed expression
 * absorbs (a conversion, a call's keyword-name tuple, a slice's None bound,
 * a for statement's iterator) has no line group; between operations of one
 * line group it belongs to that statement, not to the one after a try suite. Marks the code for py_k94_fusion. */
bool py_k94_machinery(py_code *, const uint32_t *group, size_t i);
/* K94 (borrow model): LOAD_FAST/LOAD_FAST and STORE_FAST/LOAD_FAST pairs
 * fuse only within one line. A different number of fused pairs than the
 * modelled layout (in the line groups of statements whose try cut used
 * py_k94_machinery; the whole code past four such statements) moves every
 * later offset: one deviation. */
long py_k94_fusion(const py_code *, const uint8_t *load, const uint8_t *half, const uint32_t *mi, const uint32_t *group,
    size_t n, uint32_t *first);
/* K94: 3.14 emits a loop's END_FOR and POP_ITER together in one block; a raw
 * exception range that covers one and not the other is not compiler output
 * (the recovered source would protect both). Likewise a None test protected
 * by a try body's entry (no lasti) and its NOT_TAKEN share that entry. False
 * refuses the code. */
bool py_k94_loop_exit_ranges(py_source *, const py_code *);
#endif
