/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_r4.h"
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_releases.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool original(const py_source *s, const py_code *c)
{
    uintptr_t address = (uintptr_t)c, start = (uintptr_t)s->codes;
    return address >= start && address - start < s->count * sizeof(*c) && !((address - start) % sizeof(*c)) && !c->first;
}

static bool raw_none_tail(py_source *s, const py_code *c, uint32_t end)
{
    if (end < 4 || end > c->norm.count) return false;
    const py_op *p = c->norm.ops + end - 4;
    if (p[0].id != OP(CALL) || p[1].id != OP(POP_TOP) || p[2].id != OP(LOAD_CONST)
        || p[3].id != OP(RETURN_VALUE) || p[2].raw.id == OP(RETURN_CONST)) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p[2].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

bool py_r4_decisions(py_source *s, py_code *c)
{
    if (!original(s, c) || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    for (uint32_t pc = 1; pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (p->id != OP(POP_JUMP_IF_TRUE) && p->id != OP(POP_JUMP_IF_FALSE)) continue;
        uint32_t producer = pc - 1;
        if (producer && c->norm.ops[producer].id == OP(TO_BOOL)) --producer;
        bool length = producer >= 2 && c->norm.ops[producer - 2].id == OP(GET_LEN)
            && c->norm.ops[producer - 1].id == OP(LOAD_CONST);
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && c->norm.ops[producer].id == OP(COMPARE_OP)
            && (((c->norm.ops[producer].flags & PY_BOOL) != 0) == length || producer + 1 != pc))
        {
            py_reason(c->result, c->norm.ops + producer, "comparison before a pop decision has the wrong boolean-conversion spelling");
            return false;
        }
        if (c->norm.ops[producer].id == OP(UNARY_NOT))
        {
            py_reason(c->result, c->norm.ops + producer, "pop decision consumes an explicit UNARY_NOT that conditional source folds");
            return false;
        }
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || !c->input_depths || p->target <= pc + 1
            || p->target >= c->norm.count || !raw_none_tail(s, c, p->target)) continue;
        uint32_t stop = p->target;
        while (stop < c->norm.count && !(c->norm.ops[stop].flags & (PY_JUMP | PY_STOP)))
        {
            if (!s->work) return false;
            --s->work; ++stop;
        }
        if (stop == c->norm.count || !raw_none_tail(s, c, stop + 1)) continue;
        int64_t depth = c->input_depths[c->block_at[pc]];
        for (uint32_t j = c->block_first[c->block_at[pc]]; j < pc && depth >= 0; ++j)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *q = c->norm.ops + j;
            xxbyte_python_stack_info effect;
            if (q->flags & PY_RELEASE_SPLIT) depth += q->id == OP(LOAD_FAST) ? 1 : -1;
            else if (xxbyte_python_stack_effect(c->view.mode, &q->raw, 0, &effect) == XXBYTE_STATUS_OK && (uint64_t)depth >= effect.minimum_depth)
                depth += effect.net;
            else depth = -1;
        }
        if (depth < 0)
        {
            py_reason(c->result, p, "conditional raw-None return prefix has no proven stack depth");
            return false;
        }
        /* A pending call prefix distinguishes a conditional value from a
         * statement if/else whose two suites have explicit late returns. */
        if (depth > 1)
        {
            py_reason(c->result, p, "conditional call copies raw None returns instead of RETURN_CONST");
            return false;
        }
    }
    return true;
}

bool py_r4_cleanup(py_source *s, py_code *c)
{
    if (!original(s, c) || c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
        || c->norm.count < 4) return true;
    for (size_t j = 0; j < c->exception_count; ++j)
    {
        uint32_t pc = c->exceptions[j].target;
        if (!s->work) return false;
        --s->work;
        if (pc > c->norm.count - 4) continue;
        const py_op *p = c->norm.ops + pc;
        if (p[0].id != OP(LOAD_CONST) || p[1].id != OP(STORE_FAST) || p[2].id != OP(DELETE_FAST)
            || p[1].arg != p[2].arg || p[3].id != OP(RERAISE)) continue;
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) continue;
        bool covered = false;
        for (size_t k = 0; k < c->exception_count; ++k)
        {
            if (!s->work) return false;
            --s->work;
            covered |= c->exceptions[k].first <= pc && pc < c->exceptions[k].end;
        }
        if (!covered)
        {
            py_reason(c->result, p, "named handler exceptional cleanup None has no outer unwind coverage");
            return false;
        }
    }
    return true;
}

typedef struct local_flow
{
    uint64_t *unsafe;
    uint32_t *queue;
    uint8_t *reached, *pending;
    uint32_t head, tail, queued, capacity;
} local_flow;

static void offer(local_flow *f, uint32_t block, uint64_t unsafe)
{
    if (f->reached[block] && (f->unsafe[block] | unsafe) == f->unsafe[block]) return;
    f->reached[block] = 1;
    f->unsafe[block] |= unsafe;
    if (f->pending[block]) return;
    f->queue[f->tail] = block;
    f->tail = (f->tail + 1) % f->capacity;
    ++f->queued;
    f->pending[block] = 1;
}

static uint64_t transfer(const py_op *p, uint32_t base, uint64_t unsafe)
{
    if (p->arg < base || p->arg - base >= 64) return unsafe;
    uint64_t bit = UINT64_C(1) << (p->arg - base);
    if (p->id == OP(STORE_FAST) && p->input_restore) return unsafe | bit;
    if (p->id == OP(STORE_FAST) || p->id == OP(LOAD_FAST_CHECK) || p->id == OP(LOAD_FAST)) return unsafe & ~bit;
    if (p->id == OP(DELETE_FAST) || p->id == OP(LOAD_FAST_AND_CLEAR)) return unsafe | bit;
    return unsafe;
}

bool py_r4_locals(py_source *s, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return true;
    /* Check the original graph once, before recovery. Private views can omit
     * exception edges and must inherit this decision, never recompute it. */
    if (!original(s, c)) return true;
    if (!c->block_count || c->block_count > XDC_GRAPH_MAX_BLOCKS || !c->norm.count) return true;
    uint32_t locals = c->view.metadata.fast_count;
    if (!locals) return true;
    bool loads = false;
    for (size_t pc = 0; pc < c->norm.count && !loads; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        loads = c->norm.ops[pc].id == OP(LOAD_FAST) || c->norm.ops[pc].id == OP(LOAD_FAST_CHECK);
    }
    if (!loads) return true;
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) != 0) + ((c->view.metadata.flags & 8u) != 0);
    size_t blocks = c->block_count;
    local_flow *f = (local_flow *)xdc_arena_alloc(&s->arena, sizeof(*f) + blocks * (sizeof(uint64_t) + sizeof(uint32_t) + 2));
    if (!f) return false;
    f->unsafe = (uint64_t *)(f + 1);
    f->queue = (uint32_t *)(f->unsafe + blocks);
    f->reached = (uint8_t *)(f->queue + blocks);
    f->pending = f->reached + blocks;
    f->capacity = (uint32_t)blocks;
    for (uint32_t base = 0; base < locals; base += 64)
    {
        memset(f->unsafe, 0, blocks * sizeof(uint64_t));
        memset(f->reached, 0, blocks * 2);
        f->head = f->tail = f->queued = 0;
        uint64_t entry = UINT64_MAX;
        for (uint32_t j = 0; base == 0 && j < 64 && j < parameters; ++j) entry &= ~(UINT64_C(1) << j);
        offer(f, 0, entry);
        while (f->queued)
        {
            uint32_t block = f->queue[f->head];
            f->head = (f->head + 1) % f->capacity;
            --f->queued; f->pending[block] = 0;
            /* The installed compilers track slots 64+ within each block,
             * retaining a check at a later block even for a parameter. */
            uint64_t unsafe = base >= 64 ? UINT64_MAX : f->unsafe[block];
            uint64_t exceptional = unsafe;
            uint32_t first = c->block_first[block];
            uint32_t end = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
            for (uint32_t pc = first; pc < end; ++pc)
            {
                if (!s->work) goto limit;
                --s->work;
                unsafe = transfer(c->norm.ops + pc, base, unsafe);
                exceptional |= unsafe;
            }
            /* Graph blocks split at every exception boundary. Accumulate
             * possible unbound states once per block instead of rescanning
             * the complete table for every operation. */
            for (size_t j = 0; j < c->exception_count; ++j)
            {
                if (!s->work) goto limit;
                --s->work;
                const py_exception *e = c->exceptions + j;
                if (first >= e->first && first < e->end) offer(f, c->block_at[e->target], exceptional);
            }
            if (first == end) continue;
            const py_op *last = c->norm.ops + end - 1;
            if (last->flags & PY_JUMP) offer(f, c->block_at[last->target], unsafe);
            if (!(last->flags & PY_STOP) && (!(last->flags & PY_JUMP) || (last->flags & PY_COND)) && end < c->norm.count)
                offer(f, c->block_at[end], unsafe);
        }
        for (uint32_t block = 0; block < c->block_count; ++block)
        {
            if (!f->reached[block]) continue;
            uint64_t unsafe = base >= 64 ? UINT64_MAX : f->unsafe[block];
            uint32_t end = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
            for (uint32_t pc = c->block_first[block]; pc < end; ++pc)
            {
                if (!s->work) goto limit;
                --s->work;
                const py_op *p = c->norm.ops + pc;
                /* 3.13 also uses LOAD_FAST to pass cell objects at a
                 * closure creation site. Those are not ordinary fast locals. */
                if (p->arg >= base && p->arg - base < 64 && p->arg < locals && (!c->kinds || !(c->kinds[p->arg] & 0xc0u)))
                {
                    bool unbound = (unsafe & (UINT64_C(1) << (p->arg - base))) != 0;
                    if ((p->id == OP(LOAD_FAST) && unbound) || (p->id == OP(LOAD_FAST_CHECK) && !unbound))
                    {
                        py_reason(c->result, p, unbound ? "local load lacks the compiler's unbound check"
                            : "local load has a redundant unbound check that source compilation removes");
                        return false;
                    }
                }
                unsafe = transfer(p, base, unsafe);
            }
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "local-load spelling proof work limit");
    return false;
}

bool py_r4_tables(py_source *s, const py_code *c)
{
    if (!c->table_seeds || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 11)) return true;
    if (!c->table_references)
    {
        py_reason(c->result, NULL, "retained scalar history has no constant-reference proof");
        return false;
    }
    /* 3.10/3.11 trim the unreferenced suffix after constant-condition
     * folding. An earlier unreferenced scalar survives only when a later
     * entry is retained. The reference model includes implicit None tests. */
    for (uint32_t slot = c->view.metadata.const_count; slot;)
    {
        if (!s->work) return false;
        --s->work; --slot;
        if (!slot && (c->view.metadata.flags & 1u) && !c->class_body) return true; /* Reserved docstring/None. */
        if (c->table_references[slot]) return true;
        if (c->table_seeds[slot])
        {
            if (py_tables_constant_loop_literal(s, c, slot)) continue;
            py_reason(c->result, NULL, "retained scalar history has an unused trailing constant that compilation trims");
            return false;
        }
    }
    return true;
}
