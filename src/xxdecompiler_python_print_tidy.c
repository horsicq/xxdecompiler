/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_precedence.h"
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_k95.h" /* K95 */
static bool returns_at_end(py_source *s, const py_stmt *st)
{
    if (!st) return false;
    while (st->next)
    {
        if (!s->print_work) return false;
        --s->print_work;
        st = st->next;
    }
    return st->kind == PS_RETURN || st->kind == PS_RAISE;
}
/* Implicit returns are a compiler optimization, not just a control-flow
 * equivalence. Threaded truth tests, empty arms on 3.10, and pre-3.12 nested
 * terminal branches retain different jump/NOP histories. Protected protocols,
 * loops, generators and coroutines keep their proven explicit spelling. */
static bool terminal_tree(py_source *s, const py_code *c, const py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    bool leading = true;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!s->print_work) return false;
        --s->print_work;
        switch (st->kind)
        {
        case PS_IF:
            /* A shared explicit return after an arm that falls through must
             * stay shared. Falling off that arm inserts a second return. */
            if (st->next && !st->next->next && py_print_none_return(s, st->next)
                && (!py_clone_map(s, c) || !py_clone_implicit_return(s, c, st->next))
                && (!returns_at_end(s, st->body) || (st->orelse && !returns_at_end(s, st->orelse)))) return false;
            /* K42: redirected exit copies prove the compiler's implicit exit. */
            if ((c->view.mode < XXBYTE_PYTHON_MODE(3, 12) && depth && !py_clone_map(s, c) && !py_k95_copies(s, c)) /* K95 */
                || !st->a || (st->a->kind == PE_BOOL && !py_clone_map(s, c)) || (st->a->kind == PE_COMPARE_CHAIN && !py_k95_chain_implicit(c)) /* K95 */
                || !terminal_tree(s, c, st->body, depth + 1)
                || !terminal_tree(s, c, st->orelse, depth + 1)) return false;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && !py_clone_map(s, c)
                && ((st->body && st->body->kind == PS_RETURN && !st->body->next)
                    || (st->orelse && st->orelse->kind == PS_RETURN && !st->orelse->next))) return false;
            break;
        case PS_EXPR: case PS_ASSIGN: case PS_DELETE: case PS_RETURN:
        case PS_RAISE: case PS_DEF: case PS_IMPORT: case PS_ANNOTATE:
            break;
        case PS_ASSERT: /* K95 */
            if (!py_k95_chain_implicit(c)) return false;
            break;
        case PS_PASS:
            /* CPython folds the last pass into an implicit None return. Keep
             * the explicit return after a real NOP, including erased reads
             * represented separately by a nonlocal declaration. */
            if (depth == 0 && leading && st->next && !st->next->next && py_print_none_return(s, st->next))
                return false;
            if (!py_clone_map(s, c) && !py_k95_copies(s, c) && depth == 0 && !leading) return false;
            break;

        case PS_FOR: case PS_WHILE:
            /* K42: a loop whose exit was a redirected implicit-exit copy. */
            if (!py_clone_map(s, c)) return false;
            break;
        case PS_TRY:
            /* K97: a try/except whose exits were redirected implicit-exit
             * copies (only protected 3.10/3.11 code has both). */
            if (!py_clone_map(s, c)) return false;
            break;
        default: return false;
        }
        if (st->kind != PS_PASS) leading = false;
    }
    return true;
}
bool py_print_none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    return st && st->kind == PS_RETURN && st->a && st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
bool py_print_implicit_returns(py_source *s, const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14)
        && !(c->view.metadata.flags & (0x20u | 0x80u | 0x200u)) && !c->class_body
        && terminal_tree(s, c, c->first, 0);
}
