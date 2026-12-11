/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_PYTHON_K91_H
#define XXDECOMPILER_PYTHON_K91_H
#include "xxdecompiler_python_source.h"
/* K91: after the table-order proof refused the recovered spelling of a 3.14
 * function, try the equivalent spellings of cloned exits (if/else instead of
 * two returns, a conditional value).
 * True when py_scope_order accepts one; the tree is then respelled. On false
 * the tree is unchanged. Charges the shared work budget per visited node. */
bool py_k91_tails(py_source *, py_code *);
/* K91: the final retry after py_history_order refused a 3.14 body: the order
 * proof with late-constant respelling (py_k91_fold_tables), then the exit
 * spellings with it. Exploratory order proofs of other passes never respell
 * constants. On false the tree and the result are unchanged. */
bool py_k91_order(py_source *, py_code *);
/* K91: last table-order retry of py_scope_order for 3.14. Respells every
 * constant of the late pool suffix as one folded operation without a retained
 * operand (integer shift/product/sum, small-integer quotient, string
 * repetition/concatenation) and runs the given proof again. On false the
 * expressions and the late-constant map are restored. */
bool py_k91_fold_tables(py_source *, py_code *, bool (*)(py_source *, py_code *, bool, bool));
/* K91: py314_borrow_check, then one retry with conditional returns where a
 * strong else-arm load proves the retained join. On false the tree and the
 * borrow refusal of the first check are unchanged. */
bool py_k91_borrow_check(py_source *, py_code *, bool);
/* K91 facts for the 3.14 borrow model (borrow314.c). */
typedef struct py_k91_break { struct py_k91_break *next; uint32_t store, identity; } py_k91_break;
bool py_k91_small_exit(py_source *, const py_code *, uint32_t first);
void py_k91_closure_groups(const py_code *, const uint8_t *load, uint32_t *group, size_t n);
/* K91: the hidden LOAD_CONST None of a 3.14 await / yield from / async-for step (pool_index.c). */
bool py_k91_suspension_none(const py_code *, const py_op *);
/* K91: 3.14 generator bodies whose exception table is only the wrapper and suspension cleanup (loops314.c). */
bool py_k91_generator_wrapper(const py_code *);
bool py_k91_generator_loop(const py_code *, uint32_t first, uint32_t latch);
#endif
