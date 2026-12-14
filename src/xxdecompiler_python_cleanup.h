/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XDC_PYTHON_CLEANUP_H
#define XDC_PYTHON_CLEANUP_H
#include "xxdecompiler_python_source.h"

typedef enum pending_exit
{
    EXIT_NORMAL, EXIT_RETURN, EXIT_EXCEPTION, EXIT_BREAK, EXIT_CONTINUE
} pending_exit;
typedef struct cleanup_copy
{
    uint32_t first, end, source;
    pending_exit pending;
    struct cleanup_copy *next;
} cleanup_copy;
struct py_cleanup_region
{
    uint32_t first, body_first, body_end, dispatch, unwind, after, depth;
    uint32_t cleanup_first, cleanup_end, normal_tail;
    uint32_t cleanup_return;
    uint32_t handler_end;
    cleanup_copy *copies;
    struct py_cleanup_region *next;
    bool active, asynchronous, with, return_constant, parent_return, group_parent, exception_only;
    bool graph_source, recovered, graph_pending, graph_tail, empty_finally, async_return_copy;
    uint8_t loop_mode314;
};

/* A return pair outside the protected body, handler and copy spans has
 * ordinary region provenance, including continuations before a detached
 * handler island. Do not apply a manager's pending-exit refusal to it. */
bool py_cleanup_ordinary_returns(py_source *, const py_code *, uint32_t);
/* Both normal completion and suppression must re-enter the same enclosing
 * natural loop. Recovery later checks the concrete loop exit once more. */
bool py_cleanup_shared_backedge(py_source *, const py_code *, uint32_t, uint32_t, uint32_t);
uint32_t py_cleanup_loop_resume(const py_code *, uint32_t, uint32_t);
bool py_cleanup_completed_backedge(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t);
bool py_cleanup_effect_equal(const py_op *, const py_op *);
bool py_cleanup_effect_boundary(const py_op *);
bool py_cleanup_with_copy(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t, uint32_t *);
bool py_cleanup_parent_return(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t, uint32_t, uint32_t *, uint32_t *);
bool py_cleanup_group_header(py_source *, const py_code *, const struct py_cleanup_region *, py_stmt *);
bool py_cleanup_match_suite(py_source *, const py_code *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *);
bool py_cleanup_suspension_only(py_source *, const py_code *, uint32_t, uint32_t);
bool py_cleanup_protected_resume(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t);
bool py_cleanup_nested_protection(py_source *, const py_code *, const struct py_cleanup_region *, const py_exception *);
bool py_cleanup_cloned_loop_return(py_source *, const py_code *, const struct py_cleanup_region *, uint32_t);
bool py_cleanup_terminal_raise(py_source *, const py_code *, uint32_t, uint32_t);
#endif
