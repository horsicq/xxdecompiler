/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k58.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool unwind(const py_code *c, uint32_t pc)
{
    const py_op *p = c->norm.ops;
    return pc < c->norm.count && c->norm.count - pc >= 3
        && p[pc].id == OP(COPY) && p[pc].arg == 3 && p[pc].raw.id == OP(COPY) && p[pc].raw_arg == 3
        && p[pc + 1].id == OP(POP_EXCEPT) && p[pc + 1].raw.id == OP(POP_EXCEPT)
        && p[pc + 2].id == OP(RERAISE) && p[pc + 2].arg == 1
        && p[pc + 2].raw.id == OP(RERAISE) && p[pc + 2].raw_arg == 1;
}
static bool legacy(const py_code *c, const py_try_region *r)
{
    const py_op *p = c->norm.ops;
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && r->first < c->norm.count && r->cleanup < c->norm.count
        && p[r->first].raw.id == OP(SETUP_FINALLY) && p[r->first].target == r->dispatch
        && p[r->cleanup].raw.id == OP(RERAISE) && !p[r->cleanup].raw_arg;
}
static bool flags_header(py_source *s, const py_code *c)
{
    uint32_t flags = c->view.metadata.flags;
    /* types.coroutine can set this bit at run time; a compiler does not. */
    if (flags & 0x100u) return false;
    const char *code_name = s->file ? py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false) : NULL;
    if (code_name && !strcmp(code_name, "<module>") && (flags & (1u | 2u | 4u | 8u | 16u | 32u | 0x100u | 0x200u))) return false;
    if (!(flags & 1u)) return !(flags & (2u | 4u | 8u | 16u | 32u | 0x100u | 0x200u))
        && !c->view.metadata.argcount && !c->view.metadata.kwonlyargcount && !c->view.metadata.posonlyargcount;
    if (!(flags & 2u)) return false;
    bool nested = false;
    size_t parent = c->parent;
    for (unsigned depth = 0; parent < s->count; depth++)
    {
        if (depth == 64 || !tick(s)) return false;
        if (s->codes[parent].view.metadata.flags & 1u) nested = true;
        parent = s->codes[parent].parent;
    }
    /* PEP 709 keeps the implicit compiler scope of a lambda or generator
     * expression inside an inlined comprehension. It has no code parent of
     * its own. These expression-only bodies cannot own the handler/terminal
     * protected-statement recoveries added here. */
    if (!nested && (flags & 16u) && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))
    {
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (name && (!strcmp(name, "<lambda>") || !strcmp(name, "<genexpr>")))
            for (size_t at = c->parent; at < s->count; at = s->codes[at].parent)
                for (uint32_t pc = 0; pc < s->codes[at].norm.count; pc++)
                {
                    if (!tick(s)) return false;
                    if (s->codes[at].norm.ops[pc].raw.id == OP(LOAD_FAST_AND_CLEAR)) return true;
                }
    }
    return !!(flags & 16u) == nested;
}
static bool same_protection(py_source *s, const py_code *c, uint32_t first, uint32_t second)
{
    const py_exception *a = NULL, *b = NULL;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!tick(s)) return false;
        const py_exception *e = c->exceptions + i;
        if (e->first <= first && first < e->end) a = e;
        if (e->first <= second && second < e->end) b = e;
    }
    return (!a && !b) || (a && b && a->target == b->target && a->depth == b->depth
        && a->lasti == b->lasti && a->handler_items == b->handler_items);
}
bool py_k58_input(py_source *s, const py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    if (!s->k58_flags_checked)
    {
        s->k58_flags_checked = true;
        s->k58_flags_valid = true;
        for (size_t i = 0; i < s->count; i++)
        {
            uint32_t flags = s->codes[i].view.metadata.flags;
            if (!tick(s) || (flags & ~(0x1fe0000u | 0x3ffu))
                || ((flags ^ s->codes[s->root].view.metadata.flags) & 0x1fe0000u)
                || !flags_header(s, s->codes + i)) { s->k58_flags_valid = false; break; }
        }
    }
    if (!s->k58_flags_valid)
    {
        py_reason(c->result, NULL, "protected recovery unit has inconsistent function, nested or future code flags");
        return false;
    }
    uint32_t flags = c->view.metadata.flags;
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + !!(flags & 4u) + !!(flags & 8u);
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!tick(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->id != OP(LOAD_FAST_CHECK) || p->arg >= parameters || p->arg >= 64) continue;
        bool cleared = false;
        for (uint32_t j = 0; j < c->norm.count; j++)
        {
            if (!tick(s)) return false;
            const py_op *q = c->norm.ops + j;
            if ((q->id == OP(DELETE_FAST) || q->raw.id == OP(LOAD_FAST_AND_CLEAR)) && q->arg == p->arg) cleared = true;
        }
        if (!cleared)
        {
            py_reason(c->result, p, "protected recovery checked parameter has no clearing operation");
            return false;
        }
    }
    if (c->norm.generator || (flags & (0x20u | 0x80u | 0x200u))) return true;
    for (const py_try_region *r = c->tries; r; r = r->next)
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            unsigned tests = 0;
            uint32_t last = PY_NO_INDEX;
            bool restoration_entry = false;
            for (uint32_t pc = h->first; pc < h->end; pc++)
            {
                if (!tick(s)) return false;
                const py_op *p = c->norm.ops + pc;
                if ((p->flags & PY_COND) && (p->id == OP(POP_JUMP_IF_FALSE) || p->id == OP(POP_JUMP_IF_TRUE)))
                {
                    ++tests; last = pc;
                    if (p->target < c->norm.count && c->norm.ops[p->target].id == OP(POP_EXCEPT)) restoration_entry = true;
                    if (p->target >= h->first && p->target < h->end && c->norm.ops[p->target].id == OP(JUMP_FORWARD)
                        && same_protection(s, c, pc, p->target))
                    {
                        py_reason(c->result, p, "handler conditional enters an unthreaded forward join");
                        return false;
                    }
                }
                if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
                {
                    if (p->target > pc && tests >= 3 && last != PY_NO_INDEX && c->norm.ops[last].id == OP(POP_JUMP_IF_TRUE)
                        && (restoration_entry || (p->target < c->norm.count && c->norm.ops[p->target].id == OP(POP_EXCEPT))))
                    {
                        py_reason(c->result, p, "handler negated decision joins restoration before its continuation");
                        return false;
                    }
                    tests = 0; last = PY_NO_INDEX; restoration_entry = false;
                }
                if (pc != h->pop) continue;
                for (size_t j = 0; j < c->exception_count; j++)
                {
                    if (!tick(s)) return false;
                    const py_exception *e = c->exceptions + j;
                    if (e->lasti && e->target == (h->name ? h->end : r->cleanup) && e->first <= pc && pc < e->end)
                    {
                        py_reason(c->result, p, "handler restoration is covered by its own unwind entry");
                        return false;
                    }
                }
            }
        }
    return true;
}
static bool header(py_source *s, const py_code *c)
{
    uint32_t flags = c->view.metadata.flags;
    if (!flags_header(s, c)) return false;
    if (s->file)
    {
        if (c->class_body && (flags & 3u)) return false;
        if (!c->class_body && c->parent < s->count && (flags & 3u) != 3u) return false;
        if (!c->class_body && c->parent >= s->count)
        {
            const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (!name || strcmp(name, "<module>") || (flags & 3u)) return false;
        }
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!tick(s)) return false;
        const py_op *p = c->norm.ops + pc;
        /* Creation-site closure/attribute proofs are owned by the signature
         * work. Do not expand an enclosing body through those assumptions. */
        if (p->raw.id == OP(MAKE_FUNCTION) || p->raw.id == OP(SET_FUNCTION_ATTRIBUTE)) return false;
        /* R4's original-input binding proof is not in this lane. Keep any
         * checked read on the established path, including reads outside the
         * offered handler that the newly recovered body would publish. */
        if (p->id == OP(LOAD_FAST_CHECK)) return false;
        if (pc + 1 < c->norm.count && (p[1].flags & PY_POP))
        {
            if (p->id == OP(UNARY_NOT)) return false;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && p->id == OP(COMPARE_OP) && !(p->flags & PY_BOOL)) return false;
        }
        if ((p->flags & PY_COND) && p->target < c->norm.count
            && (c->norm.ops[p->target].id == OP(POP_EXCEPT)
                || (c->norm.ops[p->target].flags & (PY_JUMP | PY_COND)) == PY_JUMP)) return false;
    }
    return true;
}
/* Review refusals that must also hold before a new exception-free view.
 * Checked local reads retain the ordinary protocol until the original-input
 * binding proof from R4 is integrated. No release spelling is erased here. */
static bool spelling(py_source *s, const py_code *c, const exception_handler *h)
{
    const py_op *p = c->norm.ops;
    for (uint32_t pc = h->first; pc < h->end; pc++)
    {
        if (!tick(s)) return false;
        const py_op *a = p + pc;
        if (a->id == OP(LOAD_FAST_CHECK)) return false;
        if (pc + 1 < h->end && (p[pc + 1].flags & PY_POP))
        {
            if (a->id == OP(UNARY_NOT)) return false;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && a->id == OP(COMPARE_OP) && !(a->flags & PY_BOOL)) return false;
        }
        if ((a->flags & (PY_JUMP | PY_COND | PY_SETUP)) == PY_JUMP)
        {
            uint32_t expected = a->target > pc ? OP(JUMP_FORWARD)
                : c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? OP(JUMP_ABSOLUTE) : OP(JUMP_BACKWARD);
            if (a->raw.id != expected) return false;
        }
        if ((a->flags & PY_JUMP) && a->target < c->norm.count
            && (p[a->target].id == OP(POP_EXCEPT)
                || (p[a->target].flags & (PY_JUMP | PY_COND)) == PY_JUMP)) return false;
        if (pc == h->pop)
            for (size_t i = 0; i < c->exception_count; i++)
            {
                if (!tick(s)) return false;
                const py_exception *e = c->exceptions + i;
                if (e->lasti && e->first <= pc && pc < e->end) return false;
            }
    }
    return true;
}
bool py_k58_handler_components(py_source *s, const py_code *c, uint8_t *reach, uint32_t *queue)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    if (!header(s, c)) return s->work != 0;
    unsigned component = 1;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s)) return false;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? !legacy(c, r) : !unwind(c, r->cleanup)) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!tick(s)) return false;
            if (component == 254) return true;
            if (h->first >= h->end || h->end > c->norm.count || reach[h->first]) continue;
            if ((c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && h->name) || !spelling(s, c, h)) continue;
            size_t head = 0, tail = 1;
            queue[0] = h->first;
            reach[h->first] = (uint8_t)++component;
            while (head < tail)
            {
                if (!tick(s)) return false;
                uint32_t pc = queue[head++];
                const py_op *p = c->norm.ops + pc;
                uint32_t next[2] = {PY_NO_INDEX, PY_NO_INDEX};
                if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP)) next[0] = p->target;
                if (!(p->flags & PY_STOP) && (p->flags & (PY_JUMP | PY_COND)) != PY_JUMP) next[1] = pc + 1;
                for (unsigned i = 0; i < 2; i++)
                {
                    uint32_t target = next[i];
                    /* Handler exits and named-binding restoration copies
                     * retain their original protocol owner, outside this
                     * component. A second root is never entered here. */
                    if (target < h->first || target >= h->end || reach[target]) continue;
                    if (tail >= c->norm.count) return false;
                    reach[target] = (uint8_t)component;
                    queue[tail++] = target;
                }
            }
        }
    }
    return s->work != 0;
}
bool py_k58_handler_active(py_source *s, const py_code *c, uint32_t suite, uint32_t pc)
{
    if (pc >= c->norm.count || c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
        || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s)) return false;
        if (!r->active || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) ? !legacy(c, r) : !unwind(c, r->cleanup))) continue;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!tick(s)) return false;
            if (pc < h->first || pc >= h->end) continue;
            if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10))
                return !suite && !h->name && c->expression_base == r->depth + 3;
            if (!suite) continue;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                if (!tick(s)) return false;
                const py_exception *e = c->exceptions + i;
                if (e->target + 1 == suite && e->first <= pc && pc < e->end && e->lasti
                    && e->target == (h->name ? h->end : r->cleanup)
                    && e->depth == r->depth + 1 && e->handler_items == 1
                    && c->expression_base == e->depth) return true;
            }
        }
    }
    return false;
}
static bool suffix_proven(py_source *s, const py_stmt *first, unsigned depth, bool no_returns)
{
    if (depth >= 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!tick(s)) return false;
        if (st->kind == PS_RETURN)
        {
            if (no_returns) return false;
            xxbyte_python_object_desc d;
            if (!st->a || (st->a->kind == PE_CONST
                && (xxbyte_python_object_info(s->file, st->a->object, &d) != XXBYTE_STATUS_OK
                    || d.kind == XXBYTE_PYTHON_OBJECT_NONE))) return false;
        }
        if (!suffix_proven(s, st->body, depth + 1, no_returns) || !suffix_proven(s, st->orelse, depth + 1, no_returns)
            || !suffix_proven(s, st->finalbody, depth + 1, no_returns)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!tick(s) || !suffix_proven(s, h->body, depth + 1, no_returns)) return false;
    }
    return true;
}
static bool terminal_table(py_source *s, const py_code *c)
{
    const py_op *p = c->norm.ops;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!tick(s)) return false;
        const py_exception *e = c->exceptions + i;
        if (unwind(c, e->target) && e->first < e->target + 3 && e->end > e->target) return false;
        for (uint32_t pc = e->first; pc < e->end; pc++)
        {
            if (!tick(s)) return false;
            /* Do not publish a terminal copy through the coverage gaps
             * reserved for K61. Return constants and restoration copies
             * must stay outside the protection removed by this spelling. */
            if (p[pc].id == OP(POP_EXCEPT)
                || (p[pc].id == OP(LOAD_CONST) && pc + 1 < c->norm.count && p[pc + 1].id == OP(RETURN_VALUE))
                || (p[pc].id == OP(RETURN_VALUE) && pc && p[pc - 1].id == OP(LOAD_CONST))) return false;
        }
    }
    return true;
}
bool py_k58_none_branch(py_source *s, const py_code *c, py_stmt *owner, unsigned arm, const py_stmt *tail)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || !(c->view.metadata.flags & 1u) || c->class_body || c->norm.generator
        || (c->view.metadata.flags & (0x20u | 0x80u | 0x200u))
        || !owner || owner->kind != PS_IF || arm || owner->orelse || !owner->next || !tail || tail->kind != PS_RETURN
        || !tail->a || tail->a->kind != PE_CONST || tail->next) return false;
    if (!header(s, c) || !terminal_table(s, c)) return false;
    py_stmt *previous = NULL;
    for (py_stmt *p = owner->body; p && p != tail; p = p->next)
    {
        if (!tick(s)) return false;
        previous = p;
    }
    if (!previous || previous->next != tail
        || (previous->kind != PS_TRY && previous->kind != PS_WITH && previous->kind != PS_FINALLY)) return false;
    uint32_t pc = tail->a->first_op;
    const py_op *ops = c->norm.ops;
    if (pc >= c->norm.count || c->norm.count - pc < 2 || ops[pc].id != OP(LOAD_CONST)
        || ops[pc + 1].id != OP(RETURN_VALUE) || (pc && ops[pc - 1].id == OP(NOP))) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12))
    {
        if (ops[pc].raw.id != OP(RETURN_CONST) || ops[pc + 1].raw.id != OP(RETURN_CONST)
            || ops[pc].raw_arg != ops[pc].arg || ops[pc + 1].raw_arg != ops[pc].arg) return false;
    }
    else if (ops[pc].raw.id != OP(LOAD_CONST) || ops[pc].raw_arg != ops[pc].arg
        || ops[pc + 1].raw.id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[pc].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_NONE || object != tail->a->object) return false;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!tick(s)) return false;
        if ((ops[j].flags & (PY_JUMP | PY_SETUP)) && ops[j].target >= pc && ops[j].target <= pc + 1) return false;
    }
    for (size_t j = 0; j < c->exception_count; j++)
    {
        if (!tick(s)) return false;
        const py_exception *e = c->exceptions + j;
        if ((e->first < pc + 2 && e->end > pc) || (e->target >= pc && e->target <= pc + 1)) return false;
    }
    /* An ordinary elif tail can still contain flattened implicit-return
     * copies. Moving it below an else would publish that unproven spelling. */
    if (!suffix_proven(s, owner->next, 0, false)) return false;
    /* A value return reconstructed behind a manager's exit call can need
     * a marker that the older copy proof did not establish (R3). */
    if (previous->kind == PS_WITH && !suffix_proven(s, previous->body, 0, true)) return false;
    /* Restore the source else instead of spelling an explicit exit after
     * the protected statement. 3.11 places different NOPs for that explicit
     * return. Every moved statement was already recovered and admitted. */
    previous->next = NULL;
    owner->orelse = owner->next;
    owner->next = NULL;
    return true;
}
bool py_k58_return_copy(const py_code *c, uint32_t normal, uint32_t suppressed)
{
    const py_op *p = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || normal >= c->norm.count || suppressed >= c->norm.count
        || c->norm.count - normal < 2 || c->norm.count - suppressed < 2
        || p[normal].id != OP(LOAD_CONST) || p[suppressed].id != OP(LOAD_CONST)
        || p[normal + 1].id != OP(RETURN_VALUE) || p[suppressed + 1].id != OP(RETURN_VALUE)) return true;
    return (p[normal].raw.id == OP(RETURN_CONST)) == (p[suppressed].raw.id == OP(RETURN_CONST))
        && (p[normal + 1].raw.id == OP(RETURN_CONST)) == (p[suppressed + 1].raw.id == OP(RETURN_CONST));
}
