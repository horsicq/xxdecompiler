/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_review_legacy.h"
#define OP(n) XXBYTE_PYTHON_ID_##n
static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
static bool tick(py_source *s, py_code *c)
{
    if (s->work) { --s->work; return true; }
    py_reason(c->result, NULL, "legacy original-input review work limit");
    return false;
}
bool py_review_legacy_interfaces(py_source *s)
{
    if (s->root >= s->count || !legacy(s->codes + s->root)) return true;
    bool invalid = false;
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        if (!tick(s, c)) return false;
        if (!(c->view.metadata.flags & 1u)) continue;
        bool nested = false;
        size_t parent = c->parent;
        for (unsigned depth = 0; parent < s->count; depth++)
        {
            if (depth == 64 || !tick(s, c)) return false;
            nested |= (s->codes[parent].view.metadata.flags & 1u) != 0;
            parent = s->codes[parent].parent;
        }
        invalid |= nested != ((c->view.metadata.flags & 16u) != 0);
    }
    if (invalid)
        for (size_t i = 0; i < s->count; i++)
        {
            if (!tick(s, s->codes + i)) return false;
            s->codes[i].damaged_refused = true;
            py_reason(s->codes[i].result, NULL, "legacy CO_NESTED flag disagrees with the original lexical parents");
        }
    return true;
}
bool py_review_legacy_input(py_source *s, py_code *c)
{
    if (!legacy(c) || !c->norm.count) return true;
    const py_op *ops = c->norm.ops;
    /* I14: also with exception regions and in generators. 3.6-3.9 append
     * LOAD_CONST None; RETURN_VALUE to a final block without a return, and the
     * peephole pass removes code behind a return in its basic block, so the
     * last instruction is always RETURN_VALUE (compile-only scan of the
     * 3.6-3.9 standard libraries: no code object ends in RAISE_VARARGS). */
    if (ops[c->norm.count - 1].raw.id == OP(RAISE_VARARGS))
    {
        py_reason(c->result, ops + c->norm.count - 1, "legacy terminal raise lacks the compiler's implicit None epilogue");
        return false;
    }
    if (c->exception_count || c->norm.generator) return true;
    /* A 255 byte disables the old peephole pass. Such histories retain
     * their existing source-line proof instead of assuming threading ran. */
    for (size_t i = 0; i < c->view.line_table_size; i++)
    {
        if (!tick(s, c)) return false;
        if (c->view.line_table[i] == 255) return true;
    }
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!tick(s, c)) return false;
        const py_op *p = ops + pc;
        if ((p->raw.id == OP(POP_JUMP_IF_FALSE) || p->raw.id == OP(POP_JUMP_IF_TRUE))
            && p->target < c->norm.count && p->target > pc && p->target
            && ops[p->target - 1].raw.id == OP(RETURN_VALUE)
            && ops[p->target].raw.id == OP(JUMP_ABSOLUTE) && ops[p->target].target <= pc)
        {
            /* Nested arms can legitimately share the final latch. Only a
             * straight returning arm owns this particular dead exit stub. */
            bool straight = true;
            for (uint32_t j = pc + 1; j + 1 < p->target; j++)
            {
                if (!tick(s, c)) return false;
                if (ops[j].flags & (PY_JUMP | PY_SETUP | PY_STOP)) { straight = false; break; }
            }
            if (!straight) continue;
            py_reason(c->result, p, "legacy conditional edge retains an unthreaded backward jump stub");
            return false;
        }
    }
    return true;
}
