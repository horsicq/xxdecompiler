/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_K84_H
#define XDC_PYTHON_K84_H
#include "xxdecompiler_python_compose.h"
/* K84: a 3.6-3.9 conditional value after a terminal statement arm has one
 * entry: no jump outside [first, join) enters (first, join]. */
bool py_k84_value_entry(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
/* K84: 3.6-3.9 post-recovery spelling proof. A printed "not" applied to one
 * identity/membership comparison compiles to the complementary comparison
 * (3.6 peephole pass, 3.7+ AST optimizer), never to COMPARE + UNARY_NOT. */
bool py_k84_finish(py_source *, py_code *);
/* K84: 3.6-3.9 "a and b and ... v or d" (and "(a or ... v) and d"): every
 * left operand but the last pops into d through the same POP_JUMP_IF_FALSE
 * (TRUE), the last keeps its value with JUMP_IF_TRUE_OR_POP (FALSE_OR_POP).
 * Returns the join (value end) and the value in *out, 0 = not this shape,
 * -1 = refused. */
int py_k84_value_chain(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *,
    py_expr *const *, size_t, py_loop *, unsigned, py_expr **);
/* K84: 3.7-3.9 compile "not E" in a jump context as E with swapped exits
 * (compiler_jump_if). A leaf identity/membership comparison or None test is
 * excluded: the AST optimizer rewrites "not (a is b)" to "a is not b". */
bool py_k84_jump_not(const py_code *, uint32_t, bool, bool);
/* K84: a 3.7-3.9 last decision term that leaves on true is spelled "not
 * value"; never after an explicit UNARY_NOT (the jump compiler removes it). */
bool py_k84_last_not(const py_code *, uint32_t, uint32_t, uint32_t);
/* K84: a 3.6 comprehension scope (<genexpr>, <listcomp>, <setcomp>, <dictcomp>).
 * Unlike a function or lambda, its code generator reserves no first constant
 * slot: slot 0 is the first constant the body allocates. */
bool py_k84_comprehension(py_source *s, const py_code *c);
bool py_k84_comprehension_scope(py_source *, const py_code *);
/* K84: the None operand of a 3.6-3.9 await/yield from (GET_AWAITABLE or
 * GET_YIELD_FROM_ITER; LOAD_CONST None; YIELD_FROM) proven by the suspension
 * protocol (gen.c) and hidden as machinery. It is still a use of its slot. */
bool py_k84_suspension_none(const py_code *, const py_op *);
/* K84: after py_dataflow refused a 3.6/3.7 code object only because its
 * stacksize exceeds the flow depth, replay the compiler's stack-depth walk
 * (all jump edges, SETUP_LOOP exits included). True, with the reason cleared,
 * when that walk gives exactly co_stacksize and no folding history exists. */
bool py_k84_compiler_stacksize(py_source *, py_code *, const py_cfg *);
#endif
