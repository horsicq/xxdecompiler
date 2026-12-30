/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_COMPOSE_H
#define XDC_PYTHON_COMPOSE_H
#include "xxdecompiler_python_source.h"
/* An inlined comprehension also protects its out-of-line restore
 * sequence. The handler needs that entry, the normal suite does not. */
static inline bool py_compose_restore_entry(const py_code *c, const py_exception *e)
{
    const py_op *ops = c->norm.ops;
    return e->first + 2 < c->norm.count && ops[e->first].id == XXBYTE_PYTHON_ID_SWAP
        && ops[e->first].arg == 2 && ops[e->first + 1].id == XXBYTE_PYTHON_ID_POP_TOP
        && ops[e->first + 2].id == XXBYTE_PYTHON_ID_SWAP;
}
struct py_loop
{
    uint32_t header, exit, normal_exit, latch;
    uint32_t clone_first, clone_end;
    unsigned body_depth;
    unsigned form;
    struct py_loop *parent;
};
typedef struct exception_handler
{
    uint32_t type_first, type_end, first, end, pop, tail, next;
    py_expr *type, *name;
    py_stmt *body;
    bool bare, effectful_tail;
    struct exception_handler *following;
} exception_handler;
struct py_try_region
{
    uint32_t first, protected_end, dispatch, cleanup, after, depth;
    uint32_t tail_first, tail_end;
    exception_handler *handlers;
    struct py_try_region *next;
    bool active;
};
/* Contract a trailing validated handler island, retaining its normal exit. */
bool py_compose_branch_tail(py_source *, const py_code *, uint32_t, uint32_t, uint32_t *);
bool py_compose_for_exit(py_source *, const py_code *, const py_loop *, uint32_t first, uint32_t tail);
bool py_compose_join(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
bool py_compose_legacy_else(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
int py_compose_latch_if(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned);
int py_loop_history_if(py_source *, py_code *, size_t, uint32_t, uint32_t, py_expr *, py_loop *, unsigned);
bool py_compose_legacy_exits(py_source *, py_code *, py_try_region *);
bool py_handler_nested_restore(py_source *, const py_code *, const py_try_region *, uint32_t);
bool py_handler_line_gaps(py_source *, py_code *);
bool py_exception_literal_tail(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
uint32_t py_legacy_handler_bound(py_source *, const py_code *, const py_try_region *, uint32_t, uint32_t);
/* Resolve handlers placed after the normal continuation. Zero preserves the
 * existing inline/terminal protocol; negative refuses this body. */
int py_compose_try_bounds(py_source *, py_code *, const py_try_region *, uint32_t, py_loop *, uint32_t *, uint32_t *, uint32_t *);
#endif
