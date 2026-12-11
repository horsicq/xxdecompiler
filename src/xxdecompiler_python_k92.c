/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k92.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool none_at(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

static uint32_t eraser(uint32_t store)
{
    switch (store)
    {
    case OP(STORE_FAST): return OP(DELETE_FAST);
    case OP(STORE_NAME): return OP(DELETE_NAME);
    case OP(STORE_GLOBAL): return OP(DELETE_GLOBAL);
    case OP(STORE_DEREF): return OP(DELETE_DEREF);
    default: return 0;
    }
}

bool py_k92_binding_reraise(const py_code *c, uint32_t pc)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && pc < c->norm.count
        && c->norm.ops[pc].raw.id == OP(RERAISE) && c->norm.ops[pc].id == OP(RERAISE) && !c->norm.ops[pc].arg;
}

bool py_k92_restore_last(py_source *s, const py_code *c, uint32_t restore)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || restore + 5 > c->norm.count) return false;
    const py_op *o = c->norm.ops;
    return none_at(s, c, restore) && eraser(o[restore + 1].raw.id) && eraser(o[restore + 1].raw.id) == o[restore + 2].raw.id
        && o[restore + 1].raw_arg == o[restore + 2].raw_arg
        && py_k92_binding_reraise(c, restore + 3) && py_k92_binding_reraise(c, restore + 4);
}

bool py_k92_binding_entry(py_source *s, const py_code *c, uint32_t setup, uint32_t dispatch)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || setup < 4 || setup >= c->norm.count
        || dispatch <= setup || dispatch + 4 > c->norm.count || !s->work) return false;
    --s->work;
    const py_op *o = c->norm.ops;
    if (o[setup].raw.id != OP(SETUP_FINALLY) || o[setup].target != dispatch
        || o[setup - 4].raw.id != OP(JUMP_IF_NOT_EXC_MATCH)
        || o[setup - 3].raw.id != OP(POP_TOP) || o[setup - 1].raw.id != OP(POP_TOP)) return false;
    uint32_t store = o[setup - 2].raw.id, erase = eraser(store);
    return erase && none_at(s, c, dispatch)
        && o[dispatch + 1].raw.id == store && o[dispatch + 1].raw_arg == o[setup - 2].raw_arg
        && o[dispatch + 2].raw.id == erase && o[dispatch + 2].raw_arg == o[setup - 2].raw_arg
        && py_k92_binding_reraise(c, dispatch + 3);
}

#define K92_UNWIND 4u
#define K92_UNITS 64u
#define RAW(i) (n->ops[(i)].raw.id)
/* The exit chain in front of RETURN_VALUE at `r`, parsed backward. kinds[]
 * receives the units innermost first ('W' a with exit, 'L' a for iterator
 * pop); *first the chain's first instruction. Returns the unit count, 0 when
 * the chain has no with exit. Without a computed return value (LOAD_CONST,
 * RETURN_VALUE) an iterator pop is a bare POP_TOP, which an expression
 * statement also ends with: there the innermost unit must be a with exit. */
static unsigned chain(const py_norm *n, uint32_t r, char *kinds, uint32_t *first)
{
    if (!r || r >= n->count || RAW(r) != OP(RETURN_VALUE)) return 0;
    bool preserve = RAW(r - 1) != OP(LOAD_CONST);
    uint32_t j = preserve ? r : r - 1, ends[K92_UNITS];
    char outer[K92_UNITS];
    unsigned count = 0;
    while (count < K92_UNITS)
    {
        uint32_t w = preserve ? 6u : 5u;
        if (j >= w && RAW(j - 1) == OP(POP_FINALLY) && !n->ops[j - 1].raw_arg && RAW(j - 2) == OP(WITH_CLEANUP_FINISH)
            && RAW(j - 3) == OP(WITH_CLEANUP_START) && RAW(j - 4) == OP(BEGIN_FINALLY)
            && (!preserve || RAW(j - 5) == OP(ROT_TWO)) && RAW(j - w) == OP(POP_BLOCK))
        {
            outer[count] = 'W', ends[count++] = j, j -= w;
            continue;
        }
        if (preserve ? (j >= 2 && RAW(j - 1) == OP(POP_TOP) && RAW(j - 2) == OP(ROT_TWO)) : (j >= 1 && RAW(j - 1) == OP(POP_TOP)))
        {
            outer[count] = 'L', ends[count++] = j, j -= preserve ? 2u : 1u;
            continue;
        }
        break;
    }
    /* outer[] is outermost first; drop unproven innermost bare pops. */
    unsigned last = 0, withs = 0;
    for (unsigned i = 0; i < count; ++i) if (outer[i] == 'W') last = i + 1, ++withs;
    if (!withs || count == K92_UNITS) return 0;
    if (!preserve) count = last;
    *first = count ? ends[count - 1] - (outer[count - 1] == 'W' ? (preserve ? 6u : 5u) : (preserve ? 2u : 1u)) : r;
    for (unsigned i = 0; i < count; ++i) kinds[i] = outer[count - 1 - i];
    return count;
}
#define K92_CALL 5u
static uint32_t store_eraser(uint32_t store)
{
    return eraser(store);
}
/* The handler-return chain in front of RETURN_VALUE at `r`; false only on a limit. */
static bool handler_chain(py_source *s, py_norm *n, py_legacy_cleanup_facts *facts, uint32_t r)
{
    bool preserve = RAW(r - 1) != OP(LOAD_CONST);
    uint32_t call = preserve ? r - 1 : r - 2;
    if (r < 4 || call < 2 || RAW(call) != OP(CALL_FINALLY) || RAW(call - 1) != OP(POP_EXCEPT) || RAW(call - 2) != OP(POP_BLOCK)) return true;
    uint32_t first = call - 2;
    if (preserve)
    {
        if (!first || RAW(first - 1) != OP(ROT_FOUR)) return true;
        --first;
    }
    else if (first && RAW(first - 1) == OP(ROT_FOUR)) return true;
    uint32_t restore = n->ops[call].target;
    if (restore <= r || restore + 4 > n->count) return true;
    /* The only enclosing block: the binding SETUP_FINALLY naming the restore. */
    uint32_t enclosing = 0, setup = PY_NO_INDEX;
    for (uint32_t k = 0; k < first; ++k)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t id = RAW(k);
        if (id != OP(SETUP_FINALLY) && id != OP(SETUP_WITH) && id != OP(SETUP_ASYNC_WITH)) continue;
        if (n->ops[k].target <= first || n->ops[k].target >= n->count) continue;
        ++enclosing, setup = k;
    }
    if (enclosing != 1 || RAW(setup) != OP(SETUP_FINALLY) || n->ops[setup].target != restore || setup < 3
        || RAW(setup - 3) != OP(POP_TOP) || RAW(setup - 1) != OP(POP_TOP)) return true;
    uint32_t store = RAW(setup - 2), erase = store_eraser(store), slot = n->ops[setup - 2].raw_arg;
    if (!erase || RAW(restore) != OP(LOAD_CONST) || RAW(restore + 1) != store || n->ops[restore + 1].raw_arg != slot
        || RAW(restore + 2) != erase || n->ops[restore + 2].raw_arg != slot || RAW(restore + 3) != OP(END_FINALLY)) return true;
    for (uint32_t k = 0; k < n->count; ++k)
    {
        if (!s->work) return false;
        --s->work;
        if ((n->ops[k].flags & (PY_JUMP | PY_SETUP)) && n->ops[k].target > first && n->ops[k].target <= r && k != call) return true;
    }
    if (!facts->roles)
    {
        facts->roles = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
        if (!facts->roles) return false;
        memset(facts->roles, 0, n->count);
    }
    if (facts->roles[call]) return true;
    facts->roles[call] = K92_CALL;
    n->ops[call].flags &= ~(uint32_t)PY_JUMP;
    return true;
}
#define K92_FCALL 6u
/* 3.8 `return` inside `try: ... finally:` (FINALLY_TRY unwind): POP_BLOCK,
 * CALL_FINALLY finally, then RETURN_VALUE or LOAD_CONST, RETURN_VALUE. The
 * only enclosing block is that try's SETUP_FINALLY, whose handler is the
 * CALL_FINALLY target and is a finally suite (not an except dispatch). */
static bool finally_chain(py_source *s, py_norm *n, py_legacy_cleanup_facts *facts, uint32_t r)
{
    bool preserve = RAW(r - 1) != OP(LOAD_CONST);
    uint32_t call = preserve ? r - 1 : r - 2;
    if (r < 3 || call < 1 || RAW(call) != OP(CALL_FINALLY) || RAW(call - 1) != OP(POP_BLOCK)) return true;
    uint32_t first = call - 1, final = n->ops[call].target;
    if (final <= r || final >= n->count || RAW(final) == OP(DUP_TOP) || RAW(final) == OP(POP_TOP)) return true;
    uint32_t enclosing = 0, setup = PY_NO_INDEX;
    for (uint32_t k = 0; k < first; ++k)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t id = RAW(k);
        if (id != OP(SETUP_FINALLY) && id != OP(SETUP_WITH) && id != OP(SETUP_ASYNC_WITH)) continue;
        if (n->ops[k].target <= first || n->ops[k].target >= n->count) continue;
        ++enclosing, setup = k;
    }
    if (enclosing != 1 || RAW(setup) != OP(SETUP_FINALLY) || n->ops[setup].target != final) return true;
    for (uint32_t k = 0; k < n->count; ++k)
    {
        if (!s->work) return false;
        --s->work;
        if ((n->ops[k].flags & (PY_JUMP | PY_SETUP)) && n->ops[k].target > first && n->ops[k].target <= r && k != call) return true;
    }
    if (!facts->roles)
    {
        facts->roles = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
        if (!facts->roles) return false;
        memset(facts->roles, 0, n->count);
    }
    if (facts->roles[call] || facts->roles[first]) return true;
    facts->roles[first] = K92_UNWIND;
    facts->roles[call] = K92_FCALL;
    n->ops[call].flags &= ~(uint32_t)PY_JUMP;
    return true;
}
bool py_k92_finally_return(const py_norm *n, uint32_t pc)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    if (!facts || !facts->roles || pc < 2 || pc >= n->count || RAW(pc) != OP(RETURN_VALUE)) return false;
    uint32_t call = RAW(pc - 1) == OP(LOAD_CONST) ? pc - 2 : pc - 1;
    return facts->roles[call] == K92_FCALL && RAW(call) == OP(CALL_FINALLY);
}
bool py_k92_handler_call(const py_norm *n, uint32_t pc)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    return facts && facts->roles && pc < n->count && facts->roles[pc] == K92_CALL && RAW(pc) == OP(CALL_FINALLY);
}
bool py_k92_call_return(const py_norm *n, uint32_t pc)
{
    if (pc < 2 || pc >= n->count || RAW(pc) != OP(RETURN_VALUE)) return false;
    return py_k92_handler_call(n, pc - 1) || (RAW(pc - 1) == OP(LOAD_CONST) && py_k92_handler_call(n, pc - 2));
}
bool py_k92_with_unwind(py_source *s, py_code *c)
{
    py_norm *n = &c->norm;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 8)) return true;
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    if (!facts) return true;
    for (uint32_t r = 1; r < n->count; ++r)
    {
        if (RAW(r) != OP(RETURN_VALUE)) continue;
        if (!s->work) return false;
        --s->work;
        if (!handler_chain(s, n, facts, r)) return false;
        if (!finally_chain(s, n, facts, r)) return false;
        char kinds[K92_UNITS];
        uint32_t first = 0;
        unsigned units = chain(n, r, kinds, &first), withs = 0;
        if (!units) continue;
        for (unsigned i = 0; i < units; ++i) withs += kinds[i] == 'W';
        /* The blocks enclosing the chain are exactly its withs, every handler after the return. */
        uint32_t enclosing = 0, with_blocks = 0;
        bool other = false;
        for (uint32_t k = 0; k < first; ++k)
        {
            if (!s->work) return false;
            --s->work;
            uint32_t id = RAW(k);
            if (id != OP(SETUP_FINALLY) && id != OP(SETUP_WITH) && id != OP(SETUP_ASYNC_WITH)) continue;
            if (n->ops[k].target <= first || n->ops[k].target >= n->count) continue;
            ++enclosing;
            if (id == OP(SETUP_WITH) && n->ops[k].target > r) ++with_blocks; else other = true;
        }
        if (other || enclosing != withs || with_blocks != withs) continue;
        /* Nothing enters the chain except at its start. */
        bool entered = false;
        for (uint32_t k = 0; k < n->count && !entered; ++k)
        {
            if (!s->work) return false;
            --s->work;
            if ((n->ops[k].flags & (PY_JUMP | PY_SETUP)) && n->ops[k].target > first && n->ops[k].target <= r) entered = true;
        }
        if (entered) continue;
        if (!facts->roles)
        {
            facts->roles = (uint8_t *)xdc_arena_alloc(&s->arena, n->count);
            if (!facts->roles) return false;
            memset(facts->roles, 0, n->count);
        }
        uint32_t stop = RAW(r - 1) == OP(LOAD_CONST) ? r - 1 : r;
        bool clash = false;
        for (uint32_t k = first; k < stop; ++k) if (facts->roles[k]) clash = true;
        if (clash) continue;
        for (uint32_t k = first; k < stop; ++k) facts->roles[k] = K92_UNWIND;
    }
    return true;
}
bool py_k92_with_return(const py_norm *n, uint32_t pc, size_t *units)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    char kinds[K92_UNITS];
    uint32_t first = 0;
    unsigned count = facts && facts->roles ? chain(n, pc, kinds, &first) : 0;
    if (!count || facts->roles[first] != K92_UNWIND) return false;
    *units = count;
    return true;
}
bool py_k92_cleanup_return(const py_norm *n, uint32_t pc, const py_value *values, size_t count)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(n);
    char kinds[K92_UNITS];
    uint32_t first = 0;
    unsigned units = facts && facts->roles ? chain(n, pc, kinds, &first) : 0;
    if (!units || units != count || facts->roles[first] != K92_UNWIND) return false;
    /* values[count - 1] is the innermost slot below the return value. */
    uint32_t previous = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (i && values[i].effect <= previous) return false;
        previous = values[i].effect;
        char kind = kinds[count - 1 - i];
        if (kind == 'L')
        {
            if (values[i].type != PY_ITERATOR || values[i].effect >= n->count || n->ops[values[i].effect].id != OP(GET_ITER)) return false;
            continue;
        }
        if (values[i].type != PY_WITH_EXIT) return false;
        const py_legacy_cleanup *r = py_legacy_cleanup_setup(n, values[i].effect);
        if (!r || !r->with || pc <= r->first || pc >= r->dispatch) return false;
    }
    return true;
}
void py_k92_unwind_prepare(py_code *c)
{
    py_legacy_cleanup_facts *facts = py_legacy_cleanup_facts_at(&c->norm);
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 8) || !facts || !facts->roles || !c->exc_skip || !c->owners) return;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
        if (facts->roles[pc] == K92_UNWIND || facts->roles[pc] == K92_CALL || facts->roles[pc] == K92_FCALL) c->exc_skip[pc] = 1, c->owners[pc] = PY_NO_INDEX;
}

static bool plain_jump(const py_op *p, uint32_t raw)
{
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP && p->raw.id == raw;
}
uint32_t py_k92_label(py_source *s, py_code *c, const struct py_try_region *r, uint32_t normal_end)
{
    py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9) || py_legacy_cleanup_erased(&c->norm) || !normal_end
        || normal_end > c->norm.count || r->after >= c->norm.count || r->after <= r->dispatch
        || r->cleanup + 1 != r->after || !py_k92_binding_reraise(c, r->cleanup)) return PY_NO_INDEX;
    const py_op *p = ops + normal_end - 1, *label = ops + r->after;
    if (!plain_jump(p, OP(JUMP_ABSOLUTE)) || p->target <= r->after || p->target >= c->norm.count
        || !plain_jump(label, OP(JUMP_FORWARD)) || label->target != p->target) return PY_NO_INDEX;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!s->work || ++clauses > 63) return PY_NO_INDEX;
        --s->work;
        uint32_t span = h->name ? 5u : 2u;
        if (h->bare || h->end <= h->first || h->end > r->cleanup || h->pop >= h->end || h->pop + span != h->end
            || ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
            || !plain_jump(ops + h->end - 1, OP(JUMP_ABSOLUTE)) || ops[h->end - 1].target != p->target) return PY_NO_INDEX;
        if (h->name && (!none_at(s, c, h->pop + 1) || !eraser(ops[h->pop + 2].raw.id)
                || ops[h->pop + 3].raw.id != eraser(ops[h->pop + 2].raw.id) || ops[h->pop + 2].raw_arg != h->name->arg
                || ops[h->pop + 3].raw_arg != h->name->arg)) return PY_NO_INDEX;
    }
    if (!clauses) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) return PY_NO_INDEX;
        --s->work;
        const py_op *q = ops + pc;
        if (!(q->flags & (PY_JUMP | PY_SETUP))) continue;
        if (pc < r->first || pc >= r->after)
        {
            if (q->target >= r->dispatch && q->target <= r->after) return PY_NO_INDEX;
        }
        else if (q->target == r->after) return PY_NO_INDEX;
    }
    ops[r->after].flags |= PY_LEGACY_DEAD;
    return r->after;
}
bool py_k92_same_label(const py_code *c, uint32_t target, uint32_t label)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && label < c->norm.count
        && plain_jump(c->norm.ops + label, OP(JUMP_FORWARD)) && (c->norm.ops[label].flags & PY_LEGACY_DEAD)
        && target > label && c->norm.ops[label].target == target;
}
bool py_k92_graph39(const py_code *c)
{
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9);
}
bool py_k92_threaded_exit(const py_code *c, uint32_t a, uint32_t b, uint32_t clean, uint32_t dispatch, uint32_t unwind)
{
    const py_op *ops = c->norm.ops;
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && a >= clean && a < unwind && b == unwind && unwind > dispatch
        && dispatch && unwind < c->norm.count && py_k92_binding_reraise(c, a)
        && (ops[dispatch - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP && ops[dispatch - 1].target == unwind;
}
bool py_k92_threaded_backward(const py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 8) && c->view.mode != XXBYTE_PYTHON_MODE(3, 9)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if ((p->raw.id == OP(POP_JUMP_IF_FALSE) || p->raw.id == OP(POP_JUMP_IF_TRUE) || p->raw.id == OP(JUMP_IF_FALSE_OR_POP)
                || p->raw.id == OP(JUMP_IF_TRUE_OR_POP)) && (p->flags & PY_JUMP) && p->target <= pc) return true;
    }
    return false;
}
bool py_k92_k66_saved(const py_code *c, uint32_t pc)
{
    const py_op *o = c->norm.ops;
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 8) && pc >= 1 && pc + 3 < c->norm.count
        && o[pc - 1].raw.id == OP(ROT_FOUR) && o[pc].raw.id == OP(POP_BLOCK) && o[pc + 1].raw.id == OP(POP_EXCEPT)
        && o[pc + 2].raw.id == OP(CALL_FINALLY) && o[pc + 3].raw.id == OP(RETURN_VALUE);
}
bool py_k92_none_tail(py_source *s, const py_code *c, uint32_t tail)
{
    /* A function body (CO_NEWLOCALS); module and class code cannot spell a return. */
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 9) && (c->view.metadata.flags & 0x2u) && tail + 1 < c->norm.count && none_at(s, c, tail)
        && c->norm.ops[tail + 1].raw.id == OP(RETURN_VALUE);
}
bool py_k92_binding_close(const py_norm *n, uint32_t mode, uint32_t setup, uint32_t pc)
{
    if (mode != XXBYTE_PYTHON_MODE(3, 9) || setup < 4 || setup >= n->count || pc + 1 >= n->count) return true;
    const py_op *o = n->ops;
    if (o[setup].raw.id != OP(SETUP_FINALLY) || o[setup - 4].raw.id != OP(JUMP_IF_NOT_EXC_MATCH)
        || o[setup - 3].raw.id != OP(POP_TOP) || o[setup - 1].raw.id != OP(POP_TOP) || !eraser(o[setup - 2].raw.id)) return true;
    uint32_t restore = o[setup].target;
    if (restore + 4 > n->count || o[restore + 1].raw.id != o[setup - 2].raw.id || o[restore + 1].raw_arg != o[setup - 2].raw_arg
        || o[restore + 3].raw.id != OP(RERAISE)) return true;
    /* compiler_unwind_fblock / compiler_try_except: POP_BLOCK, [ROT_FOUR], POP_EXCEPT. */
    return o[pc + 1].raw.id == OP(POP_EXCEPT)
        || (pc + 2 < n->count && o[pc + 1].raw.id == OP(ROT_FOUR) && o[pc + 2].raw.id == OP(POP_EXCEPT));
}
bool py_k92_unbind_entered(py_source *s, const py_code *c, uint32_t tail)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9)) return false;
    if (!s->work) return true;
    --s->work;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        const py_op *p = c->norm.ops + i;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target >= tail && p->target - tail < 3) return true;
    }
    return false;
}
bool py_k92_loop_exits(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 9)) return true;
    const py_op *o = c->norm.ops;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        if (o[i].raw.id != OP(FOR_ITER) || !(o[i].flags & PY_JUMP)) continue;
        for (uint32_t j = 0; j < c->norm.count; ++j)
        {
            if (!s->work) { py_reason(c->result, NULL, "3.9 loop exit proof work limit"); return false; }
            --s->work;
            if ((o[j].flags & PY_JUMP) && !(o[j].flags & PY_SETUP) && o[j].target == i && j >= o[i].target)
            {
                py_reason(c->result, o + j, "3.9 loop back edge lies behind the loop exit");
                return false;
            }
        }
    }
    return true;
}
