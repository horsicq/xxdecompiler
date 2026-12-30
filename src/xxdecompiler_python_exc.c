/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_f1.h"
#include "xxdecompiler_python_protected_loops.h"
#include "xxdecompiler_python_protected.h"
#include "xxdecompiler_python_exception_tail.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_r6.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_k71.h"
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_epilogues.h"
#include "xxdecompiler_python_legacy_exits56.h"
#include "xxdecompiler_python_legacy_provenance.h"
#include "xxdecompiler_python_legacy_else64.h"
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_k77.h"
#include "xxdecompiler_python_k81.h"
#include "xxdecompiler_python_k52.h"
#include "xxdecompiler_python_k58.h"
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_k80.h"
#include "xxdecompiler_python_k79.h"
#include "xxdecompiler_python_k82.h" /* K82 */
#include "xxdecompiler_python_k87.h" /* K87 */
#include "xxdecompiler_python_k92.h" /* K92 */
#include "xxdecompiler_python_k93.h" /* K93 */
#include <string.h>
#include "xxdecompiler_python_k97.h" /* K97 */
#include "xxdecompiler_python_k42.h" /* K97: py_clone_map */
#define OP(n) XXBYTE_PYTHON_ID_##n
bool py_exception_preflight(const py_norm *n, xxdecompiler_unit_code_result *r)
{
    for (size_t i = 0; i < n->count; i++)
    {
        if (n->ops[i].id == OP(RETURN_GENERATOR))
        {
            py_reason(r, n->ops + i, "generator/coroutine resume protocol requires P9");
            return false;
        }
    }
    return true;
}

/* Legacy block stacks are persistent, bounded nodes. A handler has its own
 * block, holding the previous exception triple below the current triple. */
typedef struct legacy_block
{
    uint32_t parent, depth, target;
    bool handler, initialized;
} legacy_block;
typedef struct legacy_state
{
    int32_t depth;
    uint32_t block;
    bool pending;
} legacy_state;
bool py_handler_graphs(const py_norm *n, py_cfg *g, xxdecompiler_unit_code_result *r)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint64_t work = 0;
    unsigned roots = 0;
    size_t count = g->normal.count;
    for (size_t e = 0; e < g->exception_count; e++)
    {
        const py_exception *x = g->exceptions + e;
        const py_op *p = n->ops + x->target;
        if (p->id != OP(PUSH_EXC_INFO) && !(x->handler_items == 6 && p->id == OP(COPY) && p->arg == 1)
            && !(x->handler_items == 6 && p->id == OP(POP_TOP))) continue;
        uint32_t root = g->block_at[x->target];
        if (seen[root]) continue;
        seen[root] = 1;
        if (++roots > 64)
        {
            py_reason(r, p, "handler graph exceeds 64-root limit");
            return false;
        }
        uint8_t component[XDC_GRAPH_MAX_BLOCKS] = {0};
        size_t queue[XDC_GRAPH_MAX_BLOCKS], head = 0, tail = 0;
        bool branching = false;
        component[root] = 1;
        queue[tail++] = root;
        while (head < tail)
        {
            size_t b = queue[head++];
            uint32_t last = g->blocks[b].end - 1;
            const py_op *op = n->ops + last;
            if ((op->flags & PY_COND) && op->id != OP(JUMP_IF_NOT_EXC_MATCH)
                && !(last && n->ops[last - 1].raw.id == OP(COMPARE_OP) && n->ops[last - 1].raw_arg == 10)
                && !(last && n->ops[last - 1].id == OP(CHECK_EXC_MATCH))) branching = true;
            if ((op->flags & PY_JUMP) && op->target <= last && !g->normal.reachable[g->block_at[op->target]]) branching = true;
            for (size_t next = 0; next < count; next++)
                if (g->normal.edges[b * count + next] && !g->normal.reachable[next] && !component[next])
                    component[next] = 1, queue[tail++] = next;
        }
        if (!branching)
        {
            /* Straight handler suites need only their source-loop provenance.
             * Match dispatch edges are interpreted by the exact protocol, so
             * no repeated cubic graph analysis is needed for those headers. */
            for (size_t b = 0; b < count; b++)
                if (component[b])
                {
                    for (size_t d = 0; d < count; d++)
                        g->normal.dom[b * count + d] |= g->normal.dom[(size_t)g->block_at[x->first] * count + d];
                    g->normal.dom[b * count + root] = g->normal.dom[b * count + b] = 1;
                    for (size_t h = 0; h < count; h++)
                        if (g->normal.loops[h * count + g->block_at[x->first]]) g->normal.loops[h * count + b] = 1;
                }
            continue;
        }
        xdc_graph local;
        if (xdc_graph_init(&local, count, root) != XXDECOMPILER_OK) return false;
        memcpy(local.edges, g->normal.edges, count * count);
        /* Rejoining an ordinary loop is an exit from this handler component.
         * Including the already reachable loop gives it a second artificial
         * entry and can make a reducible source graph appear irreducible. */
        for (size_t b = 0; b < count; b++)
            for (size_t d = 0; d < count; d++)
                if (g->normal.reachable[d]) local.edges[b * count + d] = 0;
        bool ok = xdc_graph_analyze(&local) == XXDECOMPILER_OK && local.reducible;
        work += local.work;
        if (!ok || work > UINT64_C(67108864))
        {
            xdc_graph_free(&local);
            py_reason(r, p, "handler graph analysis work limit");
            return false;
        }
        /* Normal edges remain unchanged. Handler-root facts apply only to
         * components unreachable from the ordinary entry. */
        for (size_t b = 0; b < count; b++)
            if (local.reachable[b] && !g->normal.reachable[b])
            {
                memcpy(g->normal.dom + b * count, local.dom + b * count, count);
                for (size_t d = 0; d < count; d++)
                    g->normal.dom[b * count + d] |= g->normal.dom[(size_t)g->block_at[x->first] * count + d];
                memcpy(g->normal.postdom + b * count, local.postdom + b * count, count);
                if (local.loops[b * count + b]) memcpy(g->normal.loops + b * count, local.loops + b * count, count);
            }
        /* A handler reached from a protected loop body is in that source
         * loop's region. Its actual normal exits still decide break/continue. */
        for (size_t h = 0; h < count; h++)
            if (g->normal.loops[h * count + g->block_at[x->first]])
                for (size_t b = 0; b < count; b++)
                    if (local.reachable[b] && !g->normal.reachable[b]) g->normal.loops[h * count + b] = 1;
        xdc_graph_free(&local);
    }
    return true;
}
static bool legacy_merge(legacy_state *states, size_t count, uint32_t pc, int64_t depth,
    uint32_t block, const xxbyte_python_code_view *v, xxdecompiler_unit_code_result *r)
{
    if (pc >= count || depth < 0 || depth > v->metadata.stacksize)
    {
        py_reason(r, NULL, "legacy handler transfer exceeds code/stack bounds");
        return false;
    }
    legacy_state *s = states + pc;
    if (s->depth < 0)
        s->depth = (int32_t)depth, s->block = block, s->pending = true;
    else if (s->depth != depth || s->block != block)
    {
        py_reason(r, NULL, "legacy block stack or value depth differs at join");
        return false;
    }
    return true;
}
/* K74: BREAK_LOOP and CONTINUE_LOOP leave every block above their loop block
 * to the interpreter. Replay that on the solver's block stack, innermost
 * block first, and let the K74 ledger decide and record each crossing. */
static bool legacy_unwind(const py_norm *n, const legacy_state *states, const legacy_block *blocks,
    uint32_t pc, uint32_t *block, int64_t *d)
{
    uint32_t loop = py_k74_loop(n, pc);
    if (py_k74_exit(n, pc) == 3) return loop != PY_NO_INDEX && states[loop].depth >= 0 && *block == states[loop].block;
    if (loop == PY_NO_INDEX || states[loop].depth < 0 || !py_k74_begin(n, pc)) return false;
    while (*block != states[loop].block)
    {
        if (*block == PY_NO_INDEX) return false;
        const legacy_block *b = blocks + *block;
        if (!py_k74_cross(n, pc, *block / 2, b->handler, b->depth, *d)) return false;
        *d = b->depth;
        *block = b->parent;
    }
    return py_k74_arrive(n, pc, states[loop].depth, *d);
}
bool py_legacy_exceptions(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *a,
    py_cfg *g, xxdecompiler_unit_code_result *r)
{
    size_t count = n->count;
    legacy_state *states = (legacy_state *)xdc_arena_alloc(a, count * sizeof(*states));
    legacy_block *blocks = (legacy_block *)xdc_arena_alloc(a, count * 2 * sizeof(*blocks));
    uint32_t *targets = (uint32_t *)xdc_arena_alloc(a, count * sizeof(uint32_t));
    uint32_t *depths = (uint32_t *)xdc_arena_alloc(a, count * sizeof(uint32_t));
    g->exceptions = (py_exception *)xdc_arena_alloc(a, count * sizeof(py_exception));
    if (!states || !blocks || !targets || !depths || !g->exceptions)
    {
        py_reason(r, NULL, "legacy block-stack allocation limit");
        return false;
    }
    memset(blocks, 0, count * 2 * sizeof(*blocks));
    for (size_t i = 0; i < count; i++)
        states[i] = (legacy_state){-1, PY_NO_INDEX, false}, targets[i] = PY_NO_INDEX;
    states[0] = (legacy_state){0, PY_NO_INDEX, true};
    bool pending = true;
    size_t work = 0;
    while (pending)
    {
        pending = false;
        for (uint32_t pc = 0; pc < count; pc++)
        {
            if (!states[pc].pending) continue;
            if (++work > 8388608u)
            {
                py_reason(r, NULL, "legacy block-stack work limit");
                return false;
            }
            states[pc].pending = false;
            const py_op *p = n->ops + pc;
            uint32_t block = states[pc].block;
            int64_t d = states[pc].depth, unwound = -1; /* K74: depth left by a replayed CONTINUE_LOOP. */
            if (v->mode <= XXBYTE_PYTHON_MODE(3, 9) && p->id == OP(RAISE_VARARGS) && p->arg <= 2
                && block != PY_NO_INDEX && blocks[block].handler && d == (int64_t)blocks[block].depth + 3 + p->arg)
                n->ops[pc].restore_target = blocks[block].target;
            if ((p->id == OP(RETURN_VALUE) || (p->id == OP(RERAISE) && !p->arg)) && block != PY_NO_INDEX)
            {
                uint32_t handler = block;
                while (handler != PY_NO_INDEX && !blocks[handler].handler) handler = blocks[handler].parent;
                if (handler != PY_NO_INDEX && d == (int64_t)blocks[handler].depth + (p->id == OP(RETURN_VALUE) ? 4 : 6))
                    n->ops[pc].restore_target = blocks[handler].target;
            }
            xxbyte_python_stack_info effect;
            if (p->id == OP(SETUP_FINALLY) || p->id == OP(SETUP_WITH) || p->id == OP(SETUP_ASYNC_WITH))
            {
                const py_legacy_cleanup *shared = py_legacy_cleanup_setup(n, pc);
                int64_t protected_depth = d - (p->id == OP(SETUP_ASYNC_WITH)) - (shared && shared->with)
                    - (shared ? shared->unwind_slots : 0);
                uint32_t cleanup_parent = block;
                if (shared && shared->binding)
                {
                    if (block == PY_NO_INDEX || !blocks[block].handler || d != (int64_t)blocks[block].depth + 3)
                    { py_reason(r, p, "legacy binding cleanup has no exact active handler triple"); return false; }
                    if (shared->unwind_slots) cleanup_parent = blocks[block].parent;
                }
                if (protected_depth < 0)
                { py_reason(r, p, "legacy protected block starts below its value stack"); return false; } /* R9 */
                legacy_block *node = blocks + pc * 2;
                if (node->initialized && (node->parent != block || node->depth != protected_depth))
                {
                    py_reason(r, p, "legacy SETUP_FINALLY has ambiguous parent/depth");
                    return false;
                }
                *node = (legacy_block){block, (uint32_t)protected_depth, p->target, false, true};
                blocks[pc * 2 + 1] = (legacy_block){block, (uint32_t)protected_depth, p->target, true, true};
                if (!legacy_merge(states, count, p->target, protected_depth + (shared ? 0 : 6),
                        shared ? cleanup_parent : pc * 2 + 1, v, r)) return false;
                block = pc * 2;
                if (p->id == OP(SETUP_WITH)) ++d;
            }
            else if (p->id == OP(POP_BLOCK))
            {
                if (block == PY_NO_INDEX || blocks[block].handler)
                {
                    py_reason(r, p, "POP_BLOCK without a matching protected block");
                    return false;
                }
                /* K74: a 3.6/3.7 try/except body ends at its block level; those
                 * compilers never keep a value (a pending return) across POP_BLOCK. */
                if (v->mode <= XXBYTE_PYTHON_MODE(3, 7) && n->ops[block / 2].raw.id == OP(SETUP_EXCEPT) && d != (int64_t)blocks[block].depth)
                {
                    py_reason(r, p, "legacy POP_BLOCK closes a try/except body above its block level");
                    return false;
                }
                targets[pc] = blocks[block].target;
                depths[pc] = blocks[block].depth;
                if (py_k92_handler_call(n, pc + 2)) targets[pc] = PY_NO_INDEX; /* K92: no exception is raised at the binding's own POP_BLOCK */
                if (!py_k92_binding_close(n, v->mode, block / 2, pc)) /* K92 */
                {
                    py_reason(r, p, "3.9 named-handler binding block closes away from its handler exit");
                    return false;
                }
                block = blocks[block].parent;
                if (py_legacy_cleanup_effect(n, pc, &effect)) d += effect.net;
            }
            else
            {
                uint32_t protected_block = block;
                while (protected_block != PY_NO_INDEX && blocks[protected_block].handler)
                    protected_block = blocks[protected_block].parent;
                if (protected_block != PY_NO_INDEX)
                {
                    legacy_block *node = blocks + protected_block;
                    targets[pc] = node->target;
                    depths[pc] = node->depth;
                    const py_legacy_cleanup *shared = py_legacy_cleanup_target(n, node->target);
                    uint32_t cleanup_parent = node->parent;
                    if (shared && shared->unwind_slots)
                    {
                        if (cleanup_parent == PY_NO_INDEX || !blocks[cleanup_parent].handler)
                        { py_reason(r, p, "legacy shared cleanup has no enclosing handler block"); return false; } /* R9 */
                        cleanup_parent = blocks[cleanup_parent].parent;
                    }
                    if (!legacy_merge(states, count, node->target, node->depth + (shared ? 0 : 6),
                            shared ? cleanup_parent : protected_block + 1, v, r)) return false;
                }
                if (p->id == OP(POP_EXCEPT))
                {
                    /* I14: 3.6/3.7 close a handler at its saved-exception triple exactly;
                     * a value above it (a statement result popped later) is not compiler output. */
                    if (block == PY_NO_INDEX || !blocks[block].handler || d < (int64_t)blocks[block].depth + 3
                        || (v->mode <= XXBYTE_PYTHON_MODE(3, 7) && d != (int64_t)blocks[block].depth + 3))
                    {
                        py_reason(r, p, "POP_EXCEPT does not restore an exact legacy handler state");
                        return false;
                    }
                    n->ops[pc].restore_target = blocks[block].target;
                    block = blocks[block].parent;
                }
                if (py_legacy_cleanup_effect(n, pc, &effect)) {}
                else if (py_k74_exit(n, pc) == 1)
                {
                    if (!legacy_unwind(n, states, blocks, pc, &block, &d))
                    {
                        py_reason(r, p, "legacy CONTINUE_LOOP does not unwind proven blocks of its loop");
                        return false;
                    }
                    memset(&effect, 0, sizeof(effect));
                    unwound = d;
                }
                else if (py_legacy_exits56_effect(n, pc, &effect))
                {
                    if ((block != PY_NO_INDEX || py_k74_recorded(n)) && !legacy_unwind(n, states, blocks, pc, &block, &d))
                    {
                        py_reason(r, p, "legacy loop break still owns a protected or saved handler block");
                        return false;
                    }
                }
                else if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR))
                {
                    memset(&effect, 0, sizeof(effect));
                    effect.minimum_depth = (p->flags & PY_GEN_EXPR) ? 1 : 0;
                    effect.net = (p->flags & PY_ASYNC_FOR) ? 1 : 0;
                }
                else if (xxbyte_python_stack_effect(v->mode, &p->raw, 0, &effect) != XXBYTE_STATUS_OK)
                {
                    py_reason(r, p, "legacy raw stack effect unavailable");
                    return false;
                }
                if (effect.minimum_depth > (uint64_t)d)
                {
                    py_reason(r, p, "legacy raw stack effect underflow");
                    return false;
                }
                d += effect.net;
            }
            if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP))
            {
                /* K83: a 3.6/3.7 async-for step leaves through its cleanup without the iterator.
                 * 3.8-3.10 hide the async-for SETUP_FINALLY and rewrite GET_ANEXT to FOR_ITER;
                 * its exhausted edge discards the async iterator as well. */
                if ((p->flags & PY_ASYNC_FOR) && v->mode <= XXBYTE_PYTHON_MODE(3, 10))
                    memset(&effect, 0, sizeof(effect)), effect.net = -1, effect.minimum_depth = 1;
                else if (xxbyte_python_stack_effect(v->mode, &p->raw, 1, &effect) != XXBYTE_STATUS_OK)
                { py_reason(r, p, "legacy raw jump stack effect unavailable"); return false; } /* R9 */
                if (!legacy_merge(states, count, p->target, unwound >= 0 ? unwound : (int64_t)states[pc].depth + effect.net, block, v, r)) return false;
            }
            if (!(p->flags & PY_STOP) && (!(p->flags & PY_JUMP) || (p->flags & PY_COND) || (p->flags & PY_SETUP)))
            {
                if (pc + 1 >= count)
                { py_reason(r, p, "legacy block-stack replay falls past the end of code"); return false; } /* R9 */
                if (!legacy_merge(states, count, pc + 1, d, block, v, r)) return false;
            }
        }
        for (size_t i = 0; i < count; i++) pending |= states[i].pending;
    }
    /* Instruction entries are coalesced only when their full transfer agrees. */
    for (uint32_t i = 0; i < count; i++)
    {
        if (targets[i] == PY_NO_INDEX) continue;
        if (g->exception_count)
        {
            py_exception *prior = g->exceptions + g->exception_count - 1;
            if (prior->end == i && prior->target == targets[i] && prior->depth == depths[i])
            {
                prior->end = i + 1;
                continue;
            }
        }
        g->exceptions[g->exception_count++] = (py_exception){i, i + 1, targets[i], depths[i], 0, py_legacy_cleanup_target(n, targets[i]) ? 0u : 6u};
    }
    return true;
}

/* A source try has a protected range, ordered handler headers and an exact
 * unwinding epilogue. More general cleanup protocols stay separate for P8. */
static bool nonjump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}
static bool none_constant(py_source *s, py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool implicit_none(py_source *s, py_code *c, py_stmt *st)
{
    if (!st || st->kind != PS_RETURN || !st->a || st->a->kind != PE_CONST || !none_constant(s, c, st->a->first_op)) return false;
    uint32_t origin = st->a->first_op;
    /* K97: a copy K42 proved implicit (redirected entries of protected 3.10/3.11 code). */
    const uint8_t *k97_copies = py_clone_map(s, c);
    if (k97_copies && origin < c->norm.count && k97_copies[origin]) return true;
    int k97_marked = py_k97_marked_return(s, c, origin); /* K97: a return after a try's line marker NOP */
    if (k97_marked == 2) py_reason(c->result, c->norm.ops + origin, "return after a line-marker NOP has no line proof");
    if (k97_marked) return false;
    /* K47: the compiler copies an implicit exit for every predecessor, so a
     * return entered by two ordinary edges is a shared source statement. */
    unsigned entries = origin && !(c->norm.ops[origin - 1].flags & PY_STOP) && !nonjump(c->norm.ops + origin - 1)
        && !(c->exc_skip && c->exc_skip[origin - 1]);
    for (size_t i = 0; i < c->norm.count; i++)
    {
        if (!s->work) { py_reason(c->result, NULL, "protected return provenance work limit"); return false; }
        --s->work;
        if (nonjump(c->norm.ops + i) && c->norm.ops[i].target == origin) return false;
        if ((c->norm.ops[i].flags & PY_JUMP) && c->norm.ops[i].target == origin
            && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 14) && ++entries > 1) return false; /* R9: 3.14 too */
    }
    return true;
}
static bool has_try(py_stmt *st)
{
    for (; st; st = st->next) if (st->kind == PS_TRY || st->kind == PS_FINALLY || st->kind == PS_WITH) return true;
    return false;
}
static bool nested_try(py_source *s, py_stmt *st, unsigned depth)
{
    if (depth > 64) return true;
    for (; st; st = st->next)
    {
        if (!s->work) return true;
        --s->work;
        if (st->kind == PS_TRY || st->kind == PS_FINALLY || st->kind == PS_WITH
            || nested_try(s, st->body, depth + 1) || nested_try(s, st->orelse, depth + 1)) return true;
    }
    return false;
}
static void return_tail(py_source *s, py_code *c, py_stmt **first, unsigned depth)
{
    if (depth > 64) { py_reason(c->result, NULL, "protected return region depth limit"); return; }
    py_stmt **link = first;
    py_stmt *prior = NULL;
    while (*link && (*link)->next) prior = *link, link = &(*link)->next;
    if (implicit_none(s, c, *link)) *link = NULL;
    py_stmt *last = *link ? *link : prior;
    if (last && last->kind == PS_TRY && last->orelse && !last->orelse->next && implicit_none(s, c, last->orelse))
        last->orelse = NULL;
    for (py_stmt *st = *first; st; st = st->next)
        if (st->kind == PS_IF)
        {
            py_stmt **branches[2] = {&st->body, &st->orelse};
            for (unsigned b = 0; b < 2; b++)
            {
                if (!has_try(*branches[b])) continue;
                if (st == last) return_tail(s, c, branches[b], depth + 1);
                else
                {
                    py_stmt *tail = *branches[b];
                    while (tail && tail->next) tail = tail->next;
                    py_stmt *entry = *branches[b];
                    bool bare = !c->cleanups && entry && entry->kind == PS_TRY && entry->handlers
                        && !entry->handlers->type && !entry->handlers->next && !entry->finalbody;
                    if (implicit_none(s, c, tail) && !bare)
                    {
                        if (!py_k58_none_branch(s, c, st, b, tail))
                            py_reason(c->result, NULL, "implicit None continuation crosses an unproven protected branch");
                        else return_tail(s, c, &st->orelse, depth + 1);
                    }
                }
            }
        }
}
void py_exception_returns(py_source *s, py_code *c)
{
    if ((!c->tries && !c->cleanups) || (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) && !c->cleanups)) return;
    return_tail(s, c, &c->first, 0);
    c->last = NULL;
    for (py_stmt *st = c->first; st; st = st->next) c->last = st;
}
static bool claim(py_code *c, uint32_t first, uint32_t end)
{
    if (first > end || end > c->norm.count) return false;
    for (uint32_t i = first; i < end; i++) c->owners[i] = PY_NO_INDEX, c->exc_skip[i] = 1;
    return true;
}
static bool as_cleanup(py_source *s, py_code *c, uint32_t pc, py_expr *name)
{
    const py_op *ops = c->norm.ops;
    if (!name || pc + 3 > c->norm.count || !none_constant(s, c, pc)) return false;
    uint32_t store = ops[pc + 1].id, del = ops[pc + 2].id;
    if (!((store == OP(STORE_FAST) && del == OP(DELETE_FAST)) || (store == OP(STORE_NAME) && del == OP(DELETE_NAME))
            || (store == OP(STORE_DEREF) && del == OP(DELETE_DEREF)) || (store == OP(STORE_GLOBAL) && del == OP(DELETE_GLOBAL))))
        return false;
    return ops[pc + 1].arg == name->arg && ops[pc + 2].arg == name->arg;
}
static bool delete_matches_store(uint32_t store, uint32_t *del)
{
    if (store == OP(STORE_FAST)) *del = OP(DELETE_FAST);
    else if (store == OP(STORE_NAME)) *del = OP(DELETE_NAME);
    else if (store == OP(STORE_GLOBAL)) *del = OP(DELETE_GLOBAL);
    else if (store == OP(STORE_DEREF)) *del = OP(DELETE_DEREF);
    else return false;
    return true;
}
static bool modern_handlers(py_source *s, py_code *c, py_try_region *r)
{
    const py_op *ops = c->norm.ops;
    uint32_t cleanup = r->cleanup;
    if (cleanup >= c->norm.count || cleanup + 3 > c->norm.count || ops[cleanup].id != OP(COPY) || ops[cleanup].arg != 3
        || ops[cleanup + 1].id != OP(POP_EXCEPT) || ops[cleanup + 2].id != OP(RERAISE) || ops[cleanup + 2].arg != 1)
    {
        py_reason(c->result, ops + r->dispatch, "finally/with or unproven exception unwinding protocol requires P8");
        return false;
    }
    r->after = cleanup + 3;
    claim(c, cleanup, r->after);
    claim(c, r->dispatch, r->dispatch + 1);
    uint32_t pc = r->dispatch + 1;
    exception_handler **link = &r->handlers;
    for (unsigned count = 0; pc < cleanup && count < 64; count++)
    {
        if (ops[pc].id == OP(RERAISE) && !ops[pc].arg)
        {
            if (pc + 1 != cleanup) return false;
            claim(c, pc, pc + 1);
            break;
        }
        exception_handler *h = (exception_handler *)xdc_arena_alloc(&s->arena, sizeof(*h));
        if (!h) return false;
        memset(h, 0, sizeof(*h));
        uint32_t bind_store = PY_NO_INDEX, bind_arg = PY_NO_INDEX;
        h->pop = h->tail = PY_NO_INDEX;
        h->type_first = pc;
        if (ops[pc].id == OP(POP_TOP))
        {
            h->bare = true;
            h->type_end = pc;
            h->first = pc + 1;
            h->next = cleanup;
            claim(c, pc, pc + 1);
        }
        else
        {
            uint32_t match = pc;
            while (match < cleanup && ops[match].id != OP(CHECK_EXC_MATCH))
            {
                if (!s->work) return false;
                --s->work;
                ++match;
            }
            if (match == cleanup)
            {
                py_reason(c->result, ops + r->dispatch, "finally/with cleanup requires P8 pending-exit recovery");
                return false;
            }
            if (match + 2 >= cleanup || ops[match + 1].id != OP(POP_JUMP_IF_FALSE)
                || ops[match + 1].target <= match + 2 || ops[match + 1].target > cleanup) return false;
            h->type_end = match;
            h->next = ops[match + 1].target;
            uint32_t bind = match + 2;
            if (ops[bind].id == OP(STORE_FAST) || ops[bind].id == OP(STORE_NAME) || ops[bind].id == OP(STORE_DEREF)
                || ops[bind].id == OP(STORE_GLOBAL))
            {
                h->name = py_name(s, c, ops[bind].id == OP(STORE_NAME) || ops[bind].id == OP(STORE_GLOBAL)
                    ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, ops[bind].arg);
                if (!h->name) return false;
                bind_store = ops[bind].id;
                bind_arg = ops[bind].arg;
            }
            else if (ops[bind].id != OP(POP_TOP)) return false;
            h->first = bind + 1;
            claim(c, match, h->first);
        }
        h->end = h->next;
        bool pending = py_tail_cleanup_overlap(s, c, h->first, h->end);
        if (h->bare && pending && !c->exception_count) return false;
        if (h->name)
        {
            uint32_t restoration = PY_NO_INDEX;
            for (size_t j = 0; j < c->exception_count; j++)
            {
                const py_exception *e = c->exceptions + j;
                if (e->first >= h->first && e->first < h->next && e->target >= h->first && e->target < h->next
                    && as_cleanup(s, c, e->target, h->name)) restoration = e->target;
            }
            if (restoration == PY_NO_INDEX && h->next >= 4 && h->next - 4 >= h->first && bind_store != PY_NO_INDEX)
            {
                uint32_t cand = h->next - 4, del = 0;
                if (none_constant(s, c, cand) && delete_matches_store(bind_store, &del)
                    && ops[cand + 1].id == bind_store && ops[cand + 1].arg == bind_arg
                    && ops[cand + 2].id == del && ops[cand + 2].arg == bind_arg
                    && ops[cand + 3].id == OP(RERAISE) && ops[cand + 3].arg == 1)
                    restoration = cand;
            }
            if (restoration != PY_NO_INDEX)
            {
                if (restoration + 4 != h->next || ops[restoration + 3].id != OP(RERAISE)
                    || ops[restoration + 3].arg != 1) return false;
                claim(c, restoration, h->next);
                h->end = restoration;
            }
        }
        for (uint32_t j = h->first; j < h->end; j++)
        {
            if (ops[j].id != OP(POP_EXCEPT) || (c->exc_skip[j] && !pending)) continue;
            if (py_handler_nested_restore(s, c, r, j)) continue;
            if (h->pop == PY_NO_INDEX) h->pop = j;
            else h->pop = PY_NO_INDEX - 1;
            claim(c, j, j + 1);
            if (j > h->first && ops[j - 1].id == OP(SWAP) && ops[j - 1].arg == 2) claim(c, j - 1, j);
            uint32_t tail = j + 1;
            if (h->name)
            {
                if (!as_cleanup(s, c, tail, h->name)) return false;
                claim(c, tail, tail + 3);
                tail += 3;
            }
            h->tail = tail;
            while (tail < h->end && c->exc_skip[tail]) ++tail;
            h->tail = tail;
            if (tail < h->end && !((ops[tail].id == OP(LOAD_CONST)
                || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[tail].id == OP(LOAD_SMALL_INT))) && tail + 1 < h->end && ops[tail + 1].id == OP(RETURN_VALUE)) && ops[tail].id != OP(RETURN_VALUE)
                && ops[tail].id != OP(POP_TOP) && ops[tail].id != OP(POP_BLOCK) && !nonjump(ops + tail))
                h->effectful_tail = true;
        }
        if (h->pop == PY_NO_INDEX - 1 && h->effectful_tail && !py_tail_handler_copies(s, c, r, h))
        {
            py_reason(c->result, ops + h->first, "handler has cloned effectful continuations requiring exit provenance");
            return false;
        }
        if (pending && h->effectful_tail
            && !(h->tail + 1 == h->end && ops[h->tail].id == OP(RERAISE) && ops[h->tail].arg == 0))
        {
            py_reason(c->result, ops + h->first, "effectful post-handler continuation crosses an unproven cleanup boundary");
            return false;
        }
        *link = h;
        link = &h->following;
        pc = h->next;
        if (h->bare) break;
    }
    return r->handlers != NULL;
}
static bool prepare_modern(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (size_t ei = 0; ei < c->exception_count; ei++)
    {
        const py_exception *x = c->exceptions + ei;
        if (ops[x->target].id != OP(PUSH_EXC_INFO) || x->lasti
            || py_star_dispatch(c, x->target) || py_cleanup_target(c, x->target)) continue;
        py_try_region *r;
        for (r = c->tries; r && r->dispatch != x->target; r = r->next) {}
        if (r)
        {
            if (r->depth != x->depth) return false;
            if (x->first < r->first) r->first = x->first;
            if (x->end > r->protected_end) r->protected_end = x->end;
            continue;
        }
        r = (py_try_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r) return false;
        memset(r, 0, sizeof(*r));
        r->first = x->first;
        r->protected_end = x->end;
        r->dispatch = x->target;
        r->depth = x->depth;
        r->cleanup = PY_NO_INDEX;
        r->next = c->tries;
        c->tries = r;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            const py_exception *e = c->exceptions + j;
            if (e->first <= r->dispatch && e->end > r->dispatch && e->lasti && e->depth == x->depth + 1)
                r->cleanup = e->target;
        }
        if (!modern_handlers(s, c, r)) return false;
    }
    /* A try suite whose bytecode cannot raise has no exception table entry
     * targeting its handler. Recover the region from the still-emitted
     * handler blocks and the non-raising suite in front of them. */
    for (uint32_t pc = 2; pc + 1 < c->norm.count; pc++)
    {
        if (ops[pc].id != OP(PUSH_EXC_INFO) || py_star_dispatch(c, pc) || py_cleanup_target(c, pc)) continue;
        bool exists = false;
        for (py_try_region *r = c->tries; r; r = r->next) if (r->dispatch == pc) { exists = true; break; }
        for (size_t j = 0; !exists && j < c->exception_count; j++)
            if (c->exceptions[j].target == pc && !c->exceptions[j].lasti) exists = true;
        if (exists) continue;
        uint32_t cleanup = PY_NO_INDEX, hdepth = PY_NO_INDEX;
        for (size_t j = 0; j < c->exception_count; j++)
        {
            const py_exception *e = c->exceptions + j;
            if (e->first <= pc && pc < e->end && e->lasti && e->target + 3 <= c->norm.count
                && ops[e->target].id == OP(COPY) && ops[e->target].arg == 3
                && ops[e->target + 1].id == OP(POP_EXCEPT) && ops[e->target + 2].id == OP(RERAISE)
                && ops[e->target + 2].arg == 1 && e->depth)
            {
                cleanup = e->target;
                hdepth = e->depth - 1;
                break;
            }
        }
        if (cleanup == PY_NO_INDEX) continue;
        uint32_t loop_header = PY_NO_INDEX, loop_end = PY_NO_INDEX;
        for (uint32_t j = pc + 1; j < cleanup; j++)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *q = ops + j;
            if ((q->flags & (PY_JUMP | PY_COND)) == PY_JUMP && q->id == OP(JUMP_BACKWARD)
                && q->target < pc && ops[q->target].id == OP(FOR_ITER)
                && ops[q->target].target > q->target && ops[q->target].target <= c->norm.count)
            {
                loop_header = q->target;
                loop_end = ops[loop_header].target;
            }
        }
        uint32_t nop = pc;
        bool found_nop = false;
        while (nop > 0)
        {
            while (nop > 0 && ops[nop - 1].id != OP(NOP))
            {
                if (!s->work) return false;
                --s->work;
                --nop;
                if (pc - nop > 1024) { nop = 0; break; }
            }
            if (nop == 0 || ops[nop - 1].id != OP(NOP)) break;
            uint32_t candidate = nop - 1;
            if (loop_header == PY_NO_INDEX || (candidate >= loop_header && candidate < loop_end))
            {
                nop = candidate;
                found_nop = true;
                break;
            }
            nop = candidate;
        }
        if (!found_nop) continue;
        uint32_t first = PY_NO_INDEX, body_end = PY_NO_INDEX;
        bool inline_finally = false;
        struct py_cleanup_region *inline_cr = NULL;
        cleanup_copy *inline_saved = NULL;
        uint32_t inline_len = 0;
        if (nop + 1 < pc)
            for (struct py_cleanup_region *cr = c->cleanups; cr && !inline_finally; cr = cr->next)
            {
                if (cr->with || cr->cleanup_first >= cr->cleanup_end) continue;
                uint32_t len = cr->cleanup_end - cr->cleanup_first;
                if (nop + 1 + len > pc) continue;
                bool same_seq = true;
                for (uint32_t k = 0; k < len && same_seq; k++)
                {
                    if (!s->work) return false;
                    --s->work;
                    const py_op *a = ops + nop + 1 + k, *b = ops + cr->cleanup_first + k;
                    same_seq = a->id == b->id && a->arg == b->arg;
                }
                if (same_seq) { inline_finally = true; inline_cr = cr; inline_len = len; }
            }
        if (inline_finally)
        {
            /* Empty try suite followed directly by an enclosing finally's
             * inlined normal copy before the out-of-line dead handler. */
            first = (nop > 0 && ops[nop - 1].id == OP(NOP)) ? nop - 1 : nop;
            body_end = nop + 1;
        }
        else if (nop + 1 < pc && ((ops[nop + 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP))
        {
            /* Empty try suite: the marker NOP itself is `pass`, followed by
             * the enclosing loop's latch or break edge. */
            first = nop;
            body_end = nop + 1;
        }
        else
        {
            uint32_t z = nop + 1;
            bool plain = true;
            for (; z < pc; z++)
            {
                if (!s->work) return false;
                --s->work;
                const py_op *q = ops + z;
                if (q->flags & PY_STOP)
                {
                    if (q->id != OP(RETURN_VALUE) && q->id != OP(RETURN_CONST)
                        && q->id != OP(RAISE_VARARGS) && q->id != OP(RERAISE)) { plain = false; break; }
                    ++z;
                    break;
                }
                if ((q->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
                {
                    if (q->id != OP(JUMP_FORWARD) && q->id != OP(JUMP_BACKWARD)
                        && q->id != OP(JUMP_ABSOLUTE) && q->id != OP(JUMP_BACKWARD_NO_INTERRUPT)) { plain = false; break; }
                    ++z;
                    break;
                }
                if (q->id != OP(POP_TOP) && q->id != OP(LOAD_CONST) && q->id != OP(NOP)
                    && q->id != OP(LOAD_FAST) && q->id != OP(LOAD_SMALL_INT)) { plain = false; break; }
            }
            if (!plain || z > pc || !z) continue;
            first = nop + 1;
            body_end = z;
        }
        if (first == PY_NO_INDEX || body_end <= first || body_end > pc) continue;
        if (inline_finally && inline_cr && inline_cr->body_end != body_end)
        {
            cleanup_copy *kept = NULL, *saved = NULL;
            for (cleanup_copy *m = inline_cr->copies; m; m = m->next)
            {
                cleanup_copy *copy = (cleanup_copy *)xdc_arena_alloc(&s->arena, sizeof(*copy));
                if (!copy) return false;
                *copy = *m;
                if (m->pending == EXIT_EXCEPTION) { copy->next = kept; kept = copy; }
                else
                {
                    copy->next = saved; saved = copy;
                    if (!claim(c, m->first, m->end)) return false;
                }
            }
            cleanup_copy *normal = (cleanup_copy *)xdc_arena_alloc(&s->arena, sizeof(*normal));
            if (!normal) return false;
            *normal = (cleanup_copy){nop + 1, nop + 1 + inline_len, inline_cr->cleanup_first, EXIT_NORMAL, kept};
            if (!claim(c, normal->first, normal->end)) return false;
            inline_cr->copies = normal;
            inline_cr->first = first;
            inline_cr->body_first = first;
            inline_cr->body_end = body_end;
            inline_cr->normal_tail = inline_cr->after = nop + 1 + inline_len;
            inline_saved = saved;
        }
        py_try_region *r = (py_try_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r) return false;
        memset(r, 0, sizeof(*r));
        r->first = first;
        r->protected_end = body_end;
        r->dispatch = pc;
        r->depth = hdepth;
        r->cleanup = cleanup;
        r->next = c->tries;
        c->tries = r;
        if (!modern_handlers(s, c, r)) return false;
        if (inline_saved)
        {
            cleanup_copy **tail = &inline_cr->copies;
            while (*tail) tail = &(*tail)->next;
            *tail = inline_saved;
        }
    }
    return true;
}
static bool legacy_header(const py_op *ops, size_t count, uint32_t pc)
{
    return pc < count && ((ops[pc].id == OP(COPY) && ops[pc].arg == 1) || ops[pc].id == OP(POP_TOP));
}
static bool prepare_legacy(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t setup = 0; setup < c->norm.count; setup++)
    {
        if (py_legacy_cleanup_setup(&c->norm, setup)) continue;
        if (ops[setup].id != OP(SETUP_FINALLY) || !legacy_header(ops, c->norm.count, ops[setup].target)) continue;
        py_try_region *r = (py_try_region *)xdc_arena_alloc(&s->arena, sizeof(*r));
        if (!r) return false;
        memset(r, 0, sizeof(*r));
        r->first = setup;
        r->dispatch = ops[setup].target;
        r->depth = PY_NO_INDEX;
        for (size_t i = 0; i < c->exception_count; i++)
            if (c->exceptions[i].target == r->dispatch) { r->depth = c->exceptions[i].depth; break; }
        if (r->depth == PY_NO_INDEX) return false;
        r->cleanup = PY_NO_INDEX;
        r->next = c->tries;
        c->tries = r;
        uint32_t nesting = 1, stop = setup + 1;
        for (; stop < r->dispatch; stop++)
        {
            if (ops[stop].flags & PY_SETUP) ++nesting;
            else if (ops[stop].id == OP(POP_BLOCK) && !--nesting) break;
        }
        if (stop >= r->dispatch && !py_legacy_terminal_finally_try(c, setup, r->dispatch, &stop)
            && !py_legacy_handler_terminal_try(c, setup, r->dispatch)) return false;
        r->protected_end = stop;
        claim(c, setup, setup + 1);
        if (stop < r->dispatch) claim(c, stop, stop + 1);
        bool nested_setup = false;
        for (uint32_t pc = setup + 1; pc < stop; pc++)
        {
            if (!s->work) return false;
            --s->work;
            if (ops[pc].id == OP(SETUP_FINALLY) && legacy_header(ops, c->norm.count, ops[pc].target)) nested_setup = true;
        }
        /* POP_BLOCK can occur on an early break/continue as well as the
         * ordinary exit. The validated block-state entries retain all paths. */
        for (size_t i = 0; !nested_setup && i < c->exception_count; i++)
        {
            const py_exception *e = c->exceptions + i;
            if (!s->work) return false;
            --s->work;
            if (e->target != r->dispatch || e->depth != r->depth || e->first < setup || e->end > r->dispatch) continue;
            uint32_t bound = e->end;
            if (bound && ops[bound - 1].id == OP(POP_BLOCK)) --bound;
            if (bound > r->protected_end) r->protected_end = bound;
            for (uint32_t pc = e->first; pc < e->end; pc++)
            {
                if (!s->work) return false;
                --s->work;
                if (ops[pc].id == OP(POP_BLOCK)) claim(c, pc, pc + 1);
            }
        }
        if (!nested_setup && !py_compose_legacy_exits(s, c, r)) return false;
        uint32_t bound = (uint32_t)c->norm.count;
        for (uint32_t i = 0; i < setup; i++)
            if (ops[i].id == OP(SETUP_FINALLY) && ops[i].target > r->dispatch && ops[i].target < bound)
                bound = ops[i].target;
        /* A nested try inside an enclosing handler chain cannot cross the
         * enclosing clause's next-handler boundary. */
        for (py_try_region *outer = c->tries; outer; outer = outer->next)
        {
            if (outer == r || outer->first >= setup) continue;
            for (const exception_handler *h = outer->handlers; h; h = h->following)
                if (h->first <= setup && setup < h->next && h->next > r->dispatch && h->next < bound)
                    bound = h->next;
        }
        if (r->dispatch > stop + 1 && nonjump(ops + r->dispatch - 1)
            && ops[r->dispatch - 1].target > r->dispatch && ops[r->dispatch - 1].target < bound)
            bound = ops[r->dispatch - 1].target;
        uint32_t pc = r->dispatch;
        exception_handler **link = &r->handlers;
        for (unsigned count = 0; pc < bound && count < 64; count++)
        {
            if (ops[pc].id == OP(RERAISE) && !ops[pc].arg)
            {
                r->cleanup = pc;
                r->after = pc + 1;
                claim(c, pc, pc + 1);
                break;
            }
            exception_handler *h = (exception_handler *)xdc_arena_alloc(&s->arena, sizeof(*h));
            if (!h) return false;
            memset(h, 0, sizeof(*h));
            h->pop = h->tail = PY_NO_INDEX;
            h->type_first = pc;
            if (ops[pc].id == OP(POP_TOP))
            {
                h->bare = true;
                h->next = bound;
            }
            else
            {
                if (ops[pc].id != OP(COPY) || ops[pc].arg != 1) return false;
                h->type_first = pc + 1;
                claim(c, pc, pc + 1);
                uint32_t match = pc + 1;
                while (match < bound && ops[match].id != OP(JUMP_IF_NOT_EXC_MATCH)
                    && !(c->view.mode <= XXBYTE_PYTHON_MODE(3, 8) && ops[match].raw.id == OP(COMPARE_OP)
                        && ops[match].raw_arg == 10)) ++match;
                if (match >= bound) return false;
                uint32_t branch = match;
                if (ops[match].id != OP(JUMP_IF_NOT_EXC_MATCH))
                {
                    branch = match + 1;
                    if (branch >= bound || ops[branch].id != OP(POP_JUMP_IF_FALSE)) return false;
                }
                if (ops[branch].target <= branch + 3 || ops[branch].target > bound) return false;
                h->type_end = match;
                h->next = ops[branch].target;
                pc = branch + 1;
                claim(c, match, pc);
            }
            bool pending = py_tail_cleanup_overlap(s, c, pc, h->next);
            if (h->bare && pending && !c->exception_count && !py_k87_finally_handler(s, c, pc, h->next)) /* K87 */
            {
                py_reason(c->result, ops + pc, "bare handler crosses an unproven pending cleanup state");
                return false;
            }
            if (pc + 3 > h->next || ops[pc].id != OP(POP_TOP) || ops[pc + 2].id != OP(POP_TOP)) return false;
            if (ops[pc + 1].id != OP(POP_TOP))
            {
                uint32_t store = ops[pc + 1].id;
                if (store != OP(STORE_FAST) && store != OP(STORE_NAME) && store != OP(STORE_DEREF) && store != OP(STORE_GLOBAL)) return false;
                h->name = py_name(s, c, store == OP(STORE_NAME) || store == OP(STORE_GLOBAL)
                    ? XXBYTE_PYTHON_CODE_NAMES : XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, ops[pc + 1].arg);
                if (!h->name) return false;
            }
            claim(c, pc, pc + 3);
            h->first = pc + 3;
            h->end = h->next;
            if (h->bare) bound = h->end = h->next = py_k69_handler_bound(s, c, r, h->first,
                py_legacy_handler_bound(s, c, r, h->first, h->end));
            if (h->bare) bound = h->end = h->next = py_k78_handler_bound(s, c, r, h->first, h->end);
            if (h->bare && bound != PY_NO_INDEX) bound = h->end = h->next = py_k87_handler_return_end(s, c, r, h->first, h->end); /* K87 */
            if (bound == PY_NO_INDEX || !s->work) return false;
            if (h->bare && !py_r6_bare_reraiser(s, c, r, h)) return false; /* R6 */
            if (h->name)
            {
                const py_legacy_cleanup *binding = py_legacy_cleanup_setup(&c->norm, h->first);
                if (binding && binding->binding && py_legacy_cleanup_binding(c, h->first, h->end, h->name))
                {
                    claim(c, h->first, h->first + 1);
                    ++h->first;
                    claim(c, binding->body_end, h->end);
                    h->end = binding->body_end;
                }
                else if (binding && py_k69_binding(s, c, h->first, h->end, h->name))
                {
                    claim(c, h->first, h->first + 1);
                    ++h->first;
                    claim(c, binding->body_end, h->end - 1);
                    h->pop = c->view.mode == XXBYTE_PYTHON_MODE(3, 6) ? binding->body_end + 1 : binding->end + 1;
                    h->tail = h->end - 1;
                }
                else if (binding && py_k81_binding(s, c, h->first, h->end, h->name, &h->pop)) /* K81 */
                {
                    claim(c, h->first, h->first + 1);
                    ++h->first;
                    claim(c, binding->body_end, h->end - 1);
                    h->tail = h->end - 1;
                }
                else if (binding && c->view.mode == XXBYTE_PYTHON_MODE(3, 8)
                    && binding->binding && binding->body_end == binding->dispatch
                    && ops[h->first].id == OP(SETUP_FINALLY
                    && ops[h->first].target == binding->dispatch)
                    && binding->dispatch >= 2
                    && ops[binding->dispatch - 2].raw.id == OP(CALL_FINALLY)
                    && py_k92_call_return(&c->norm, binding->dispatch - 1)
                    && r->dispatch && r->dispatch < c->norm.count
                    && (ops[r->dispatch - 1].id == OP(RETURN_VALUE)
                        || ops[r->dispatch - 1].raw.id == OP(JUMP_FORWARD)))
                {
                    claim(c, h->first, h->first + 1);
                    ++h->first;
                    claim(c, binding->body_end, h->end);
                    h->end = binding->body_end;
                }
                else
                {
                uint32_t restore = h->first < h->end ? ops[h->first].target : PY_NO_INDEX;
                if (ops[h->first].id != OP(SETUP_FINALLY) || restore + 4 != h->end
                    || !as_cleanup(s, c, restore, h->name) || ops[restore + 3].id != OP(RERAISE)
                    || (ops[restore + 3].arg != 1 && !py_k92_binding_entry(s, c, h->first, restore))) return false; /* K92 */
                claim(c, h->first, h->first + 1);
                ++h->first;
                claim(c, restore, h->end);
                h->end = restore;
                }
            }
            pending = h->pop == PY_NO_INDEX && py_tail_cleanup_overlap(s, c, h->first, h->end);
            for (uint32_t j = h->first; j < h->end; j++)
            {
                if (ops[j].id == OP(POP_BLOCK)) claim(c, j, j + 1);
                if (ops[j].id != OP(POP_EXCEPT)) continue;
                if (h->name && py_k92_handler_call(&c->norm, j + 1)) /* K92 */
                {
                    /* 3.8 return through the binding restore: the 3.7 return of a
                     * handler, which has no handler exit of its own. */
                    claim(c, j, j + 2);
                    if (j > h->first + 1 && ops[j - 1].id == OP(POP_BLOCK) && ops[j - 2].id == OP(ROT_FOUR)) claim(c, j - 2, j - 1);
                    continue;
                }
                if (!pending && (c->exc_skip[j] || py_handler_nested_restore(s, c, r, j))) continue;
                h->pop = h->pop == PY_NO_INDEX ? j : PY_NO_INDEX - 1;
                claim(c, j, j + 1);
                if (j > h->first && ops[j - 1].id == OP(ROT_FOUR)) claim(c, j - 1, j);
                uint32_t tail = j + 1;
                if (h->name)
                {
                    if (!as_cleanup(s, c, tail, h->name)) return false;
                    if (py_k92_unbind_entered(s, c, tail)) /* K92 */
                    {
                        py_reason(c->result, ops + tail, "3.9 named-handler unbinding copy is entered by a jump");
                        return false;
                    }
                    claim(c, tail, tail + 3);
                    tail += 3;
                }
                h->tail = tail;
                if (!pending)
                {
                    while (tail < h->end && c->exc_skip[tail]) ++tail;
                    h->tail = tail;
                }
                if (tail < h->end && !((ops[tail].id == OP(LOAD_CONST)
                    || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[tail].id == OP(LOAD_SMALL_INT))) && tail + 1 < h->end && ops[tail + 1].id == OP(RETURN_VALUE)) && ops[tail].id != OP(RETURN_VALUE)
                    && ops[tail].id != OP(POP_TOP) && ops[tail].id != OP(POP_BLOCK) && !nonjump(ops + tail))
                    h->effectful_tail = true;
            }
            if (h->bare && c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && h->tail != PY_NO_INDEX
                && h->tail != PY_NO_INDEX - 1 && h->tail < h->end && ops[h->tail].id == OP(RETURN_VALUE))
            {
                bound = h->end = h->next = h->tail + 1;
                h->effectful_tail = false;
            }
            else if (h->bare && c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && h->tail != PY_NO_INDEX
                && h->tail != PY_NO_INDEX - 1 && h->tail < h->end && r->dispatch
                && (ops[r->dispatch - 1].flags & PY_STOP)
                && (ops[h->tail].id == OP(SETUP_FINALLY) || ops[h->tail].id == OP(SETUP_LOOP)
                    || ops[h->tail].id == OP(SETUP_WITH) || ops[h->tail].id == OP(SETUP_ASYNC_WITH)))
            {
                bound = h->end = h->next = h->tail;
                h->effectful_tail = false;
            }
            if (h->bare)
                for (size_t header = 0; header < c->block_count; header++)
                    if (c->loops[header * c->block_count + c->block_at[setup]] && !py_tail_bare_loop(s, c, r, h)
                        && !py_k69_bare_loop(s, c, r, h) && !py_k78_bare_loop(s, c, r, h))
                    {
                        py_reason(c->result, ops + setup, "legacy bare-handler loop boundary is not proven");
                        return false;
                    }
            if (h->pop == PY_NO_INDEX - 1 && h->effectful_tail && !py_tail_handler_copies(s, c, r, h))
            {
                py_reason(c->result, ops + h->first, "legacy handler has cloned effectful continuations requiring exit provenance");
                return false;
            }
            if (pending && h->effectful_tail)
            {
                py_reason(c->result, ops + h->first, "effectful post-handler continuation crosses an unproven cleanup boundary");
                return false;
            }
            *link = h;
            link = &h->following;
            pc = h->next;
            if (h->bare) { r->after = bound; break; }
        }
        if (!r->handlers || !r->after) return false;
    }
    if (!c->tries && !c->cleanups)
    {
        py_reason(c->result, NULL, "finally cleanup requires P8 pending-exit recovery");
        return false;
    }
    for (uint32_t i = 0; i < c->norm.count; i++)
        if (ops[i].id == OP(SETUP_FINALLY) && !c->exc_skip[i] && !py_cleanup_target(c, ops[i].target))
        {
            py_reason(c->result, ops + i, "finally cleanup requires P8 pending-exit recovery");
            return false;
        }
    return true;
}
bool py_exception_prepare(py_source *s, py_code *c)
{
    if (!c->exception_count) return true;
    if (c->exception_count > 4096)
    {
        py_reason(c->result, NULL, "exception recovery exceeds 4096-entry limit");
        return false;
    }
    c->exc_skip = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count);
    c->exception_claimed = (uint8_t *)xdc_arena_alloc(&s->arena, c->exception_count);
    if (!c->exc_skip || !c->exception_claimed) return false;
    memset(c->exc_skip, 0, c->norm.count);
    memset(c->exception_claimed, 0, c->exception_count);
    if (py_pending_finally(c) || py_pending_manager(c)) return true;
    if (!py_cleanup_prepare(s, c)) return false;
    if (!py_k80_legacy_exit_entries(s, c)) return false; /* K80 */
    if (!py_handler_line_gaps(s, c)) return false;
    for (size_t i = 1; i < c->exception_count; i++)
        if (c->exceptions[i].first < c->exceptions[i - 1].end)
        {
            py_reason(c->result, NULL, "overlapping/unordered exception entries are not a proven compiler protocol");
            return false;
        }
    if (!py_star_prepare(s, c)) return false;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11))
    {
        if (!prepare_legacy(s, c))
        {
            py_reason(c->result, NULL, "legacy handler header or cleanup is not proven");
            return false;
        }
    }
    else if (!prepare_modern(s, c)) return false;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11))
        for (py_try_region *r = c->tries; r; r = r->next)
        {
            uint32_t normal_end = r->first;
            bool extended = false;
            for (size_t i = 0; i < c->exception_count; i++)
            {
                const py_exception *e = c->exceptions + i;
                bool restoration = py_compose_restore_entry(c, e);
                /* Out-of-line suspension cleanup has the same handler as its
                 * SEND region, but does not extend the source try suite over
                 * an intervening unprotected else/continuation. Its entry is
                 * retained and claimed through this handler below. */
                if (e->target == r->dispatch && !restoration
                    && !py_cleanup_out_of_line(c, e->first, e->end)
                    && !(c->norm.ops[e->first].raw.id == OP(CLEANUP_THROW)
                        && py_gen_unreachable(&c->norm, e->first, e->end)))
                {
                    extended = true;
                    if (e->end > normal_end) normal_end = e->end;
                }
            }
            /* A dead handler region has no eligible table entry and keeps the
             * suite bound proven when the region was reconstructed. */
            if (!extended && r->protected_end > normal_end) normal_end = r->protected_end;
            r->protected_end = normal_end;
            if (normal_end < r->dispatch && c->norm.ops[normal_end].id == OP(NOP) && r->handlers->bare && !r->handlers->following
                && !py_k80_next_try(s, c, r, normal_end) && !py_k80_nop_try_marker(s, c, r, normal_end)
                && !py_k80_nested_try_marker(s, c, r, normal_end) && !py_k80_return_tail_marker(s, c, r, normal_end))
            {
                py_reason(c->result, c->norm.ops + normal_end, "finally exit marker requires P8 pending-exit recovery");
                return false;
            }
            for (exception_handler *h = r->handlers; h; h = h->following)
                if (h->bare)
                    for (size_t header = 0; header < c->block_count; header++)
                        if (c->loops[header * c->block_count + c->block_at[r->first]] && !py_tail_bare_loop(s, c, r, h))
                        {
                            py_reason(c->result, c->norm.ops + r->first, "bare-handler loop exit scheduling requires provenance");
                            return false;
                        }
        }
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        for (py_try_region *r = c->tries; r; r = r->next)
        {
            if (!s->work) return false;
            --s->work;
            bool legacy = c->view.mode <= XXBYTE_PYTHON_MODE(3, 10);
            if (e->target == r->dispatch && e->depth == r->depth && !e->lasti && e->first >= r->first && e->end <= r->dispatch)
                c->exception_claimed[i] = 1;
            if (!legacy && e->target == r->cleanup && e->depth == r->depth + 1 && e->lasti
                && e->first >= r->dispatch && e->end <= r->cleanup) c->exception_claimed[i] = 1;
            for (exception_handler *h = r->handlers; h; h = h->following)
                if (h->name && e->target == h->end && as_cleanup(s, c, h->end, h->name)
                    && e->depth == r->depth + (legacy ? 3u : 1u) && e->lasti == (legacy ? 0u : 1u)
                    && e->first >= h->first && e->end <= h->end) c->exception_claimed[i] = 1;
        }
    }
    /* An outer exception entry covers the inner handler's unwind epilogue.
     * That proves the nesting even when the inner table takes precedence
     * over the outer table for every instruction in the inner try body. */
    for (unsigned pass = 0; pass < 64; pass++)
    {
        bool changed = false;
        for (py_try_region *outer = c->tries; outer; outer = outer->next)
            for (py_try_region *inner = c->tries; inner; inner = inner->next)
            {
                if (!s->work) return false;
                --s->work;
                if (inner == outer || inner->cleanup >= outer->dispatch || inner->first >= outer->first) continue;
                for (size_t i = 0; i < c->exception_count; i++)
                {
                    if (!s->work) return false;
                    --s->work;
                    const py_exception *e = c->exceptions + i;
                    if (e->target == outer->dispatch && e->first <= inner->cleanup && e->end >= inner->after)
                        outer->first = inner->first, changed = true;
                }
            }
        for (py_try_region *outer = c->tries; outer; outer = outer->next)
            for (const struct py_cleanup_region *inner = c->cleanups; inner; inner = inner->next)
            {
                if (!s->work) return false;
                --s->work;
                if (inner->with || !inner->unwind || inner->body_first >= outer->first
                    || inner->dispatch >= outer->dispatch) continue;
                for (size_t i = 0; i < c->exception_count; i++)
                {
                    if (!s->work) return false;
                    --s->work;
                    const py_exception *e = c->exceptions + i;
                    if (e->target == outer->dispatch && e->first <= inner->unwind
                        && e->end >= inner->handler_end)
                    {
                        outer->first = inner->body_first;
                        changed = true;
                        break;
                    }
                }
            }
        if (!changed)
        {
            return true;
        }
    }
    py_reason(c->result, NULL, "exception nesting exceeds 64-region limit");
    return false;
}
static void part(py_code *dest, const py_code *source)
{
    *dest = *source;
    dest->first = dest->last = NULL;
    dest->seen_return = false;
    dest->return_value = NULL;
    dest->deferred_first = dest->deferred_end = 0;
}
static bool same_op(const py_op *a, const py_op *b)
{
    return a->id == b->id && a->arg == b->arg && a->flags == b->flags && !(a->flags & PY_JUMP);
}
static bool same_exit_sequence(const py_code *c, uint32_t a, uint32_t b, uint32_t *length)
{
    const py_op *ops = c->norm.ops;
    if (length) *length = 0;
    if (a >= c->norm.count || b >= c->norm.count || a == b) return false;
    for (uint32_t n = 0; n < 16 && a + n < c->norm.count && b + n < c->norm.count; n++)
    {
        const py_op *x = ops + a + n, *y = ops + b + n;
        if (!same_op(x, y) || (x->flags & (PY_JUMP | PY_SETUP))) return false;
        if (x->flags & PY_STOP)
        {
            if (!n) return false;
            if (length) *length = n + 1;
            return true;
        }
    }
    return false;
}
static bool cloned_exit_op(const py_op *a, const py_op *b)
{
    if (same_op(a, b)) return true;
    /* 3.12+ checks a handler's local load when the protected assignment
     * may not have bound the local on every exceptional path. */
    return a->arg == b->arg && a->flags == b->flags && !(a->flags & PY_JUMP)
        && ((a->id == OP(LOAD_FAST) && b->id == OP(LOAD_FAST_CHECK))
            || (a->id == OP(LOAD_FAST_CHECK) && b->id == OP(LOAD_FAST)));
}
/* 3.10-3.13 copy a short terminal return expression into a handler that
 * falls through to the continuation outside an enclosing branch. The copied
 * block is not source in the handler: claim it as a cloned exit of the
 * matching jump target outside the try region. */
static bool handler_outer_clone(py_source *s, py_code *c, const py_try_region *r, exception_handler *h,
    uint32_t suite_end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || suite_end <= h->tail || suite_end > c->norm.count || suite_end - h->tail > 8
        || suite_end - h->tail < 2) return false;
    uint32_t length = suite_end - h->tail;
    int depth = 0;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = ops + h->tail + j;
        if (p->id == OP(RETURN_VALUE))
        {
            if (j + 1 != length || depth != 1) return false;
            --depth;
            continue;
        }
        if (p->flags & (PY_JUMP | PY_SETUP | PY_COND | PY_STOP | PY_GEN_SKIP | PY_GEN_EXPR)) return false;
        switch (p->id)
        {
        case OP(LOAD_FAST): case OP(LOAD_FAST_CHECK): case OP(LOAD_CONST): case OP(LOAD_NAME):
        case OP(LOAD_GLOBAL): case OP(LOAD_DEREF):
            if (j + 1 == length || ++depth > 2) return false;
            break;
        default:
            return false;
        }
    }
    if (depth) return false;
    uint32_t source = PY_NO_INDEX;
    for (uint32_t j = 0; j < c->norm.count; j++)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *q = ops + j;
        if (!(q->flags & PY_JUMP) || q->target >= c->norm.count || q->target + length > c->norm.count) continue;
        uint32_t t = q->target;
        if (t >= h->first && t < h->end) continue;
        if (t >= r->first && t < r->dispatch) continue;
        if (t >= r->after && t < r->after) continue;
        bool same = true;
        for (uint32_t k = 0; k < length; k++)
        {
            if (!s->work) return false;
            --s->work;
            if (!same_op(ops + t + k, ops + h->tail + k)) { same = false; break; }
        }
        if (!same) continue;
        if (source == PY_NO_INDEX) source = t;
        else if (source != t) return false;
    }
    if (source == PY_NO_INDEX) return false;
    for (uint32_t j = 0; j < length; j++)
    {
        if (!s->work) return false;
        --s->work;
        c->owners[h->tail + j] = PY_NO_INDEX;
        c->exc_skip[h->tail + j] = 1;
        c->edges[h->tail + j] = (py_edge_annotation){PY_EDGE_CLONED_EXIT, source + j, PY_NO_INDEX};
    }
    return true;
}
/* 3.13 appends class plumbing (__static_attributes__ tuple and the implicit
 * None return) behind a terminal protected suite. The handler's fallthrough
 * copy belongs to the class body, not the handler; the printed class
 * regenerates it from the recovered suite. */
static bool class_static_tail(py_source *s, py_code *c, exception_handler *h, uint32_t suite_end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 13) || !c->class_body || h->tail == PY_NO_INDEX
        || h->tail == PY_NO_INDEX - 1 || suite_end <= h->tail || suite_end - h->tail != 4) return false;
    uint32_t at = h->tail;
    if (ops[at].id != OP(LOAD_CONST) || ops[at + 1].id != OP(STORE_NAME) || ops[at + 2].id != OP(LOAD_CONST)
        || ops[at + 3].id != OP(RETURN_VALUE) || !(ops[at + 3].flags & PY_STOP)) return false;
    for (uint32_t j = at; j < suite_end; j++)
        if (!s->work) return false;
        else --s->work;
    xxbyte_python_object object, attributes;
    xxbyte_python_object name;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at].arg, &attributes) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, attributes, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at + 2].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], ops[at + 1].arg, &name) != XXBYTE_STATUS_OK)
        return false;
    const char *text = py_text(s, name, false);
    if (!text || strcmp(text, "__static_attributes__")) return false;
    c->static_attributes = attributes;
    for (uint32_t j = at; j < suite_end; j++)
    {
        c->owners[j] = PY_NO_INDEX;
        c->exc_skip[j] = 1;
        c->edges[j] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
    }
    return true;
}
static bool handler_for_header(const py_code *c, uint32_t pc, uint32_t normal)
{
    if (!c || c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || pc + 2 >= normal || normal > c->norm.count
        || c->norm.ops[pc].id != OP(FOR_ITER) || c->norm.ops[pc].raw.id != OP(FOR_ITER)) return false;
    uint32_t setup = pc + 2;
    uint32_t store = c->norm.ops[pc + 1].id;
    if (store != OP(STORE_FAST) && store != OP(STORE_NAME) && store != OP(STORE_GLOBAL)
        && store != OP(STORE_DEREF)) return false;
    if (c->norm.ops[setup].id != OP(SETUP_FINALLY)) return false;
    uint32_t dispatch = c->norm.ops[setup].target;
    if (dispatch <= setup || dispatch >= normal) return false;
    for (uint32_t j = dispatch; j < normal; j++)
    {
        const py_op *p = c->norm.ops + j;
        if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP && p->target == pc) return true;
    }
    return false;
}
/* 3.10 legacy: at the end of a bare handler containing a nested try, the
 * compiler emits the nested handler's restore POP_EXCEPT followed by the
 * enclosing handler's exit POP_EXCEPT and the implicit return None. The
 * handler parser counts the first and leaves the second at h->tail. When the
 * line table has no new source line on that exit and the trailing constant is
 * None, the copy is compiler cleanup, not a source statement. */
/* A nested handler inside the out-of-line copy of an enclosing finally ends
 * with POP_EXCEPT; RERAISE 0, which re-raises the pending outer exception
 * after the handler completes. It is compiler continuation, not a source
 * statement of the inner handler. */
static bool modern_handler_pending_reraise(py_source *s, py_code *c, exception_handler *h, uint32_t suite_end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || h->tail == PY_NO_INDEX || h->tail == PY_NO_INDEX - 1 || h->tail + 1 != suite_end
        || h->tail + 1 != h->end || !h->tail || ops[h->tail - 1].id != OP(POP_EXCEPT)
        || ops[h->tail].id != OP(RERAISE) || ops[h->tail].arg != 0) return false;
    bool enclosed = false;
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->dispatch <= h->first && h->end <= r->handler_end) { enclosed = true; break; }
    }
    if (!enclosed) return false;
    c->owners[h->tail] = PY_NO_INDEX;
    c->exc_skip[h->tail] = 1;
    c->edges[h->tail] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
    h->effectful_tail = false;
    return true;
}
static bool legacy_handler_implicit_tail(py_source *s, py_code *c, const py_try_region *r,
    exception_handler *h, uint32_t suite_end)
{
    const py_op *ops = c->norm.ops;
    if (!r || !h || c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || !h->bare
        || h->tail == PY_NO_INDEX || h->tail == PY_NO_INDEX - 1 || h->pop == PY_NO_INDEX
        || h->pop == PY_NO_INDEX - 1 || h->tail != h->pop + 1
        || suite_end != h->end || h->tail + 3 != suite_end) return false;
    uint32_t at = h->tail;
    if (!at || ops[at - 1].id != OP(POP_EXCEPT) || ops[at].id != OP(POP_EXCEPT)
        || ops[at + 1].id != OP(LOAD_CONST) || ops[at + 2].id != OP(RETURN_VALUE)
        || !(ops[at + 2].flags & PY_STOP) || !py_handler_nested_restore(s, c, r, at)) return false;
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (ops[at + 1].arg >= c->view.metadata.const_count
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at + 1].arg, &object) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    if (py_f1_same_line(s, c, at, at - 1) != 1) return false;
    for (uint32_t j = at; j < suite_end; ++j)
    {
        if (!s->work) return false;
        --s->work;
        c->owners[j] = PY_NO_INDEX;
        c->exc_skip[j] = 1;
        c->edges[j] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
    }
    h->effectful_tail = false;
    return true;
}
static py_stmt *append_try(py_source *s, py_code *c)
{
    py_stmt *st = (py_stmt *)xdc_arena_alloc(&s->arena, sizeof(*st));
    if (!st) return NULL;
    memset(st, 0, sizeof(*st));
    st->kind = PS_TRY;
    st->identity = ++s->next_value;
    if (c->last) c->last->next = st;
    else c->first = st;
    c->last = st;
    return st;
}
int py_exception_region(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *loop, unsigned depth, uint32_t *after)
{
    py_try_region *region = NULL;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && c->exc_skip && c->exc_skip[first]) return 0;
    uint32_t start = first;
    while (start < end && c->norm.ops[start].id == OP(NOP)) ++start;
    /* A legacy SETUP is already the try prologue. A preceding NOP is a
     * separate source/erased-loop marker, recovered by the enclosing range. */
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && start != first)
        for (uint32_t pc = first; pc < start; ++pc)
        {
            if (!s->work) return -1;
            --s->work;
            /* Normalized loop plumbing is not an explicit source NOP. */
            if (c->norm.ops[pc].raw.id != OP(SETUP_LOOP) && c->norm.ops[pc].raw.id != OP(POP_BLOCK)) return 0;
        }
    for (py_try_region *r = c->tries; r; r = r->next)
        if (!r->active && (r->first == first || r->first == start
                || (r->first == first + 1 && py_k97_forever_marker(s, c, first + 1))) /* K97 */
            && (!region || r->after > region->after)) region = r;
    if (!region) return 0;
    if (start > first && first + 1 < c->norm.count && c->block_count
        && (c->loops[(size_t)c->block_at[first] * c->block_count + c->block_at[first]]
            || c->loops[(size_t)c->block_at[first + 1] * c->block_count + c->block_at[first + 1]]))
    {
        uint32_t headers = 0;
        for (const py_try_region *r = c->tries; r; r = r->next)
            if (r->first == start) ++headers;
        if (start - first > headers) return 0;
    }
    bool explicit_prologue = false;
    if (first + 1 < region->first && c->norm.ops[first + 1].id == OP(NOP))
    {
        bool nested = false;
        for (py_try_region *r = c->tries; r; r = r->next)
            nested |= r != region && !r->active && r->first == region->first && r->after < region->after;
        for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
            nested |= !r->active && r->first == first + 1 && r->body_first <= region->first
                && r->handler_end <= region->dispatch;
        if (!nested)
        {
            if (!py_tail_nop_prologue(s, c, first, region->first))
            {
                py_reason(c->result, c->norm.ops + first, "folded protected prologue has unproven NOP coverage");
                return -1;
            }
            explicit_prologue = true;
        }
    }
    region->active = true;
    const py_op *ops = c->norm.ops;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    py_code body, otherwise, continuation;
    size_t top = 0;
    uint32_t protected_end = region->protected_end, normal_end = region->dispatch, common = 0, join = region->after;
    normal_end = py_k97_tail_limit(c, protected_end, normal_end); /* K97: trailing await-throw stubs are machinery */
    if (py_k97_covered_exit(c, region, protected_end)) /* K97 */
    {
        py_reason(c->result, ops + protected_end - 1, "try entry covers the jump that leaves its protected body");
        goto refuse;
    }
    bool sequential_context = false, literal_tail = false;
    int composed = py_compose_try_bounds(s, c, region, end, loop, &protected_end, &normal_end, &join);
    if (composed < 0) goto refuse;
    /* Out-of-line handlers after a modern for body: the protected suite's
     * conditional exit and break path continue through the loop latch before
     * the body end. Keep that compiler loop-control tail inside the suite
     * bound so branch recovery can prove the break/continue edges. */
    if (composed == 1 && c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && loop && loop->form == 1
        && protected_end == normal_end && normal_end == join && protected_end < end && region->dispatch > end)
    {
        unsigned exits = 0, latches = 0;
        bool loop_tail = true, tail_content = false;
        for (uint32_t pc = protected_end; pc < end; pc++)
        {
            const py_op *q = ops + pc;
            if ((q->flags & (PY_JUMP | PY_COND)) == PY_JUMP)
            {
                if (q->id == OP(JUMP_BACKWARD) && q->target == loop->header) ++latches;
                else if (q->target == loop->exit) ++exits;
                else loop_tail = false;
            }
            else if (q->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) loop_tail = false;
            else if (q->flags & PY_STOP)
            {
                if (q->id != OP(RETURN_VALUE) && q->id != OP(RAISE_VARARGS) && q->id != OP(RERAISE)) loop_tail = false;
                tail_content = true;
            }
            else if (q->id == OP(POP_TOP)) tail_content = true;
            else if (q->id == OP(LOAD_CONST) || q->id == OP(LOAD_SMALL_INT)) tail_content = true;
            else if (q->id != OP(NOP)) loop_tail = false;
        }
        if (loop_tail && tail_content && exits <= 1 && latches <= 1 && exits + latches >= 1)
            protected_end = normal_end = join = end;
    }
    if (py_protected_loop_return(s, c, loop, protected_end, end)
        || py_k79_try_return(s, c, region, loop, protected_end, end)) /* K79: the same suffix in a natural for loop */
    {
        protected_end += 3;
        normal_end = join = protected_end;
        composed = 1;
    }
    uint32_t literal_end = region->dispatch < end ? region->dispatch : end;
    if ((composed == 0 || composed == 2 || composed == 3)
        && py_exception_literal_tail(s, c, region, protected_end, literal_end))
    {
        protected_end = normal_end = literal_end;
        composed = 1;
        literal_tail = true;
    }
    if (!literal_tail)
    {
        /* K52: non-raising exits behind the protected range still end the try suite. */
        uint32_t before_tail = protected_end;
        uint32_t marker, tail = py_k52_try_tail(s, c, region, protected_end, normal_end, &marker);
        if (marker != PY_NO_INDEX) claim(c, marker, marker + 1);
        protected_end = tail;
        if (protected_end == before_tail && loop && protected_end < normal_end
            && protected_end < c->norm.count && ops[protected_end].id == OP(JUMP_BACKWARD)
            && (ops[protected_end].flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && ops[protected_end].target == loop->header && protected_end + 1 < normal_end)
        {
            bool joined = false;
            for (uint32_t pc = region->first; pc < protected_end; pc++)
                if ((ops[pc].flags & PY_JUMP) && ops[pc].target == protected_end + 1) joined = true;
            if (joined) ++protected_end;
        }
    }
    if (py_k80_return_end(s, c, protected_end, normal_end)) ++protected_end;
    bool cleanup_continuation = py_cleanup_continuation(c, protected_end);
    if (cleanup_continuation) normal_end = protected_end, join = protected_end;
    for (py_try_region *r = c->tries; r; r = r->next)
        if (r != region && r->active && r->protected_end <= region->first && r->dispatch > protected_end
            && (r->dispatch < normal_end || (composed == 2 && r->dispatch == normal_end)))
            normal_end = r->dispatch, sequential_context = true;
    uint32_t loop_control = PY_NO_INDEX;
    bool early_outer = false;
    uint32_t legacy_else_first = 0, legacy_else_end = 0, legacy_tail_first = 0, legacy_tail_end = 0;
    if (!stack || depth > 64 || protected_end > normal_end) goto refuse;
    part(&body, c); part(&otherwise, c); part(&continuation, c);
    if (composed) body.region_exit = join;
    ++body.suspension_level;
    /* Terminal normal paths have no jump over the handler block. A common
     * unprotected suffix is factored out only after byte-for-byte comparison. */
    uint32_t control = protected_end;
    while (control < normal_end && c->exc_skip[control]) ++control;
    if (composed == 1 || composed == 3) { /* Logical normal bound proven independently of handler placement. */ }
    else if (loop && control < normal_end && nonjump(ops + control)
        && (ops[control].target < region->first || py_k78_try_header(c, region, loop, control, normal_end)))
    {
        loop_control = control;
        normal_end = protected_end;
        bool restored_latches = true, split = false;
        for (uint32_t j = protected_end; j < region->dispatch; j++)
        {
            if (!s->work) goto refuse;
            --s->work;
            if (c->exc_skip[j]) continue;
            if (!nonjump(ops + j) || ops[j].target != ops[control].target) restored_latches = false;
        }
        for (uint32_t j = region->first; j < protected_end; j++)
            if ((ops[j].flags & PY_COND) && ops[j].target >= protected_end && ops[j].target < region->dispatch) split = true;
        if (split && restored_latches) protected_end = normal_end = region->dispatch, loop_control = PY_NO_INDEX;
        join = region->after <= end ? region->after : loop_control + 1;
    }
    else if (loop && control == protected_end && py_k87_break_gap(s, c, region, loop, control, normal_end)) /* K87 */
    {
        protected_end = normal_end = region->dispatch;
        join = region->after;
    }
    else if (py_k79_else_latch(s, c, region, loop, protected_end, normal_end, end))
    {
        /* K79: the else suite ends at the threaded latch (3.11, try/except/else last in a loop body). */
        loop_control = --normal_end;
        join = region->after;
    }
    else if (loop && normal_end > protected_end + 1
        && (ops[normal_end - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && (ops[normal_end - 1].id == OP(JUMP_BACKWARD) || ops[normal_end - 1].id == OP(JUMP_ABSOLUTE))
        && ops[normal_end - 1].target == loop->header)
    {
        /* The try suite's normal completion reaches the loop latch; a branch
         * of the suite may return through an unprotected tail before it. */
        loop_control = normal_end - 1;
        protected_end = normal_end = loop_control;
        join = region->after;
    }
    else if (normal_end > protected_end && nonjump(ops + normal_end - 1))
    {
        uint32_t legacy_label = py_k69_label(s, c, region, normal_end);
        if (legacy_label == PY_NO_INDEX) legacy_label = py_k81_label(s, c, region, normal_end); /* K81 */
        if (legacy_label == PY_NO_INDEX) legacy_label = py_k92_label(s, c, region, normal_end); /* K92 */
        if (legacy_label == PY_NO_INDEX - 1)
        {
            py_reason(c->result, ops + normal_end - 1, "legacy source label requires an absolute threaded try exit");
            goto refuse;
        }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
            && ops[normal_end - 1].raw.id != OP(JUMP_FORWARD) && legacy_label == PY_NO_INDEX)
        {
            py_reason(c->result, ops + normal_end - 1, "legacy try normal exit is not JUMP_FORWARD");
            goto refuse;
        }
        join = ops[normal_end - 1].target;
        if (legacy_label != PY_NO_INDEX) join = legacy_label;
        uint32_t legacy_join = py_protected_legacy_else(s, c, region, join, end);
        if (!legacy_join) legacy_join = py_legacy_bare_else(s, c, region, join, end);
        if (!legacy_join) legacy_join = py_legacy_exits56_else(s, c, region, join, end);
        if (!legacy_join) legacy_join = py_legacy_else64(s, c, region, join, end);
        if (!legacy_join) legacy_join = py_k69_else(s, c, region, join, end);
        if (!legacy_join) legacy_join = py_k81_else(s, c, region, join, end); /* K81 */
        if (join < region->after && join < region->first)
            for (py_try_region *outer = c->tries; outer; outer = outer->next)
            {
                if (!s->work) goto refuse;
                --s->work;
                if (outer != region && outer->active && outer->depth < region->depth
                    && outer->dispatch < region->first && region->after <= outer->cleanup
                    && outer->cleanup < c->norm.count && join == outer->protected_end)
                    early_outer = true;
            }
        if ((join < region->after && !early_outer) || (join > end && join != c->region_exit
            && !(loop && join == loop->exit && end == loop->normal_exit))) goto refuse;
        claim(c, normal_end - 1, normal_end);
        --normal_end;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && protected_end + 1 == normal_end
            && ops[protected_end].id == OP(POP_BLOCK))
        {
            claim(c, protected_end, protected_end + 1);
            ++protected_end;
        }
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && py_compose_legacy_else(s, c, region, join, end))
        {
            legacy_else_first = join;
            legacy_else_end = end;
            join = c->region_exit;
        }
        else if (legacy_join)
        {
            /* I14: a loop the else suite opens ends inside the suite (K81 class 6: a moved SETUP_LOOP operand). */
            if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 8))
                for (uint32_t j = join; j < legacy_join; j++)
                    if (ops[j].raw.id == OP(SETUP_LOOP) && ops[j].target > legacy_join)
                    {
                        py_reason(c->result, ops + j, "legacy else-suite loop ends behind the suite");
                        goto refuse;
                    }
            legacy_else_first = join;
            legacy_else_end = legacy_join;
            join = legacy_else_end;
        }
        else if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) && join < end)
        {
            uint32_t last = end;
            bool candidate = true, found = false;
            uint32_t conditional_end = 0;
            for (uint32_t j = join; j < last; j++)
            {
                if ((ops[j].flags & PY_STOP) && j + 1 != last) candidate = false;
                if (!(ops[j].flags & PY_JUMP)) continue;
                /* On 3.10 the compiler can copy a terminal return into
                 * the handler, threading a successful arm's condition to
                 * the original return. Require the exact same suffix. */
                if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || !(ops[j].flags & PY_COND)
                    || ops[j].target <= j || ops[j].target >= last
                    || (conditional_end && conditional_end != ops[j].target))
                    candidate = false;
                conditional_end = ops[j].target;
            }
            if (candidate && (ops[last - 1].flags & PY_STOP))
            {
                uint32_t shared = last - join;
                for (exception_handler *h = region->handlers; h; h = h->following)
                    if (h->pop != PY_NO_INDEX && h->pop != PY_NO_INDEX - 1 && h->tail < h->end)
                    {
                        if (h->tail + 1 == py_legacy_bare_suite_end(c, h) && nonjump(ops + h->tail) && ops[h->tail].target == join)
                        {
                            /* This handler joins the actual continuation. It
                             * has no cloned suffix to factor into the try. */
                            found = false;
                            break;
                        }
                        uint32_t n = 0;
                        while (n < shared && n < h->end - h->tail && same_op(ops + last - 1 - n, ops + h->end - 1 - n)) ++n;
                        if (n < shared) shared = n;
                        found = true;
                    }
                if (shared && ops[last - shared].id == OP(RETURN_VALUE)) shared = 0;
                if (found && (!conditional_end || last - shared == conditional_end))
                {
                    legacy_else_first = join;
                    legacy_else_end = last - shared;
                    legacy_tail_first = last - shared;
                    legacy_tail_end = last;
                    common = shared;
                    join = last;
                }
            }
        }
    }
    else
    {
        common = normal_end - protected_end;
        for (exception_handler *h = region->handlers; h; h = h->following)
        {
            if (h->pop == PY_NO_INDEX || h->pop == PY_NO_INDEX - 1 || h->tail >= h->end) continue;
            uint32_t n = 0;
            while (n < common && n < h->end - h->tail && cloned_exit_op(ops + normal_end - 1 - n, ops + h->end - 1 - n)) ++n;
            if (n < common) common = n;
        }
        bool tail = false;
        for (exception_handler *h = region->handlers; h; h = h->following)
            tail |= h->pop != PY_NO_INDEX && h->pop != PY_NO_INDEX - 1 && h->tail < h->end;
        if (!tail) common = 0;
        if (common && ops[normal_end - common].id == OP(RETURN_VALUE)) common = 0;
        /* K47: 3.11 copies only the line-less implicit `return None` into a
         * handler. Any other shared suffix is an explicit handler return. */
        if (common && c->view.mode == XXBYTE_PYTHON_MODE(3, 11)
            && !(common == 2 && none_constant(s, c, normal_end - 2) && ops[normal_end - 1].id == OP(RETURN_VALUE))) common = 0;
        /* K47: 3.13 keeps a line marker (NOP) in front of a continuation that
         * a conditional edge enters behind a terminal arm. Without that
         * marker the shared suffix is the last statement of the suite. */
        if (common && c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && normal_end - common > protected_end
            && (ops[normal_end - common - 1].flags & PY_STOP))
            for (uint32_t j = protected_end; j < normal_end - common; j++)
            {
                if (!s->work) goto refuse;
                --s->work;
                if ((ops[j].flags & PY_COND) && ops[j].target == normal_end - common) { common = 0; break; }
            }
    }
    if (region->tail_end && region->tail_end == normal_end && region->tail_first >= protected_end)
        common = region->tail_end - region->tail_first;
    if (common && normal_end > protected_end + common)
        for (py_try_region *r = c->tries; r; r = r->next)
        {
            if (!s->work) goto refuse;
            --s->work;
            if (r != region && r->first >= protected_end && r->first < region->dispatch && r->dispatch > region->dispatch)
                common = 0;
        }
    if (!py_tail_bare_cleanup_body(s, c, region, protected_end)) goto refuse;
    uint32_t k82_else; /* K82 */
    if (py_legacy_protected_else(s, c, region, loop, end))
    {
        legacy_else_first = region->after;
        legacy_else_end = join = loop->latch;
    }
    else if ((k82_else = py_k82_protected_else(s, c, region, loop, end)) != 0) /* K82 */
        legacy_else_first = region->after, legacy_else_end = join = k82_else;
    uint32_t body_first = region->first;
    if (!explicit_prologue && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
        && first + 1 < body_first && ops[first + 1].id == OP(NOP)) body_first = first + 1;
    if (!explicit_prologue && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
        && body_first == first && ops[body_first].id == OP(NOP) && body_first + 1 < protected_end)
        ++body_first;
    if (!py_recover_range(s, &body, index, body_first, protected_end, stack, &top, loop, depth + 1)) goto refuse;
    if (top)
    {
        common = 0;
        while (protected_end < normal_end && c->exc_skip[protected_end]) ++protected_end;
        if (protected_end >= normal_end || ops[protected_end].id != OP(RETURN_VALUE)
            || !py_recover_range(s, &body, index, protected_end, protected_end + 1, stack, &top, loop, depth + 1)) goto refuse;
        ++protected_end;
    }
    if (top) goto refuse;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && loop && loop->form == 3 && join == loop->exit && protected_end < c->norm.count
        && nonjump(ops + protected_end) && ops[protected_end].target == join
        && (!body.last || body.last->kind != PS_BREAK))
    {
        if (!py_add_stmt(s, &body, PS_BREAK, NULL, NULL)) goto refuse;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && loop && loop->form == 1 && join == loop->exit && end == loop->normal_exit
        && normal_end < c->norm.count && nonjump(ops + normal_end) && ops[normal_end].target == join
        && (!body.last || body.last->kind != PS_BREAK))
    {
        bool pop_top = false;
        for (uint32_t j = protected_end; j < normal_end; j++)
        {
            if (!s->work) goto refuse;
            --s->work;
            if (ops[j].id == OP(POP_TOP)) pop_top = true;
        }
        if (pop_top && !py_add_stmt(s, &body, PS_BREAK, NULL, NULL)) goto refuse;
    }
    uint32_t tail_first = normal_end - common, tail_end = normal_end;
    if (legacy_tail_end) tail_first = legacy_tail_first, tail_end = legacy_tail_end;
    if (body.deferred_end > body.deferred_first)
    {
        common = body.deferred_end - body.deferred_first;
        tail_first = body.deferred_first;
        tail_end = body.deferred_end;
    }
    uint32_t normal_common = common;
    if (!common && !body.deferred_end && (body.seen_return
            || (normal_end > protected_end && (ops[normal_end - 1].flags & PY_STOP))))
        for (exception_handler *h = region->handlers; h; h = h->following)
        {
            if (h->pop == PY_NO_INDEX || h->pop == PY_NO_INDEX - 1 || h->tail >= h->end) continue;
            /* A potentially raising continuation evaluated after POP_EXCEPT
             * belongs outside the handler. A handler return evaluates its
             * value before restoring exception state. Literal returns are
             * allowed to be scheduled after restoration by the compiler. */
            if (ops[h->tail].id != OP(LOAD_CONST)
                && !(c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && ops[h->tail].id == OP(LOAD_SMALL_INT))
                && ops[h->tail].id != OP(RETURN_VALUE)
                && (ops[h->end - 1].id == OP(RETURN_VALUE) || ops[h->end - 1].id == OP(RAISE_VARARGS))
                && !(ops[h->tail].flags & PY_JUMP))
            {
                common = h->end - h->tail;
                bool cloned = normal_end >= protected_end + common;
                if (!cloned && c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && region->depth > 0)
                {
                    common = normal_common = 0;
                    tail_first = tail_end = normal_end;
                    break;
                }
                for (uint32_t j = 0; cloned && j < common; ++j)
                {
                    if (!s->work) goto refuse;
                    --s->work;
                    cloned = cloned_exit_op(ops + normal_end - common + j, ops + h->tail + j);
                }
                if (!cloned && c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && common == 3
                    && h->end == h->tail + 3 && normal_end >= protected_end + 3
                    && ops[h->tail].id == OP(POP_TOP) && ops[h->tail + 1].id == OP(LOAD_CONST)
                    && ops[h->tail + 2].id == OP(RETURN_VALUE)
                    && ops[normal_end - 3].id == OP(POP_TOP) && ops[normal_end - 2].id == OP(LOAD_CONST)
                    && ops[normal_end - 1].id == OP(RETURN_VALUE))
                {
                    /* 3.10: distinct literal returns of the protected suite
                     * and a looping handler share the instruction schedule,
                     * not a source suffix. Keep both as their own returns. */
                    common = normal_common = 0;
                    tail_first = tail_end = normal_end;
                    break;
                }
                normal_common = !cloned && py_k71_separate_tail(s, c, region, h, protected_end, normal_end) ? 0 : common;
                if (cloned)
                    for (uint32_t j = 0; j < common; ++j)
                    {
                        c->owners[normal_end - common + j] = PY_NO_INDEX;
                        c->edges[normal_end - common + j] =
                            (py_edge_annotation){PY_EDGE_CLONED_EXIT, h->tail + j, PY_NO_INDEX};
                    }
                tail_first = h->tail;
                tail_end = h->end;
                break;
            }
        }
    while (common && c->exc_skip[tail_first]) ++tail_first, --common;
    if (normal_common) normal_common = common;
    uint32_t leading_else_marker = PY_NO_INDEX, otherwise_first = protected_end;
    uint32_t otherwise_last = normal_end > normal_common ? normal_end - normal_common : protected_end;
    if (!body.deferred_end && !legacy_tail_end && otherwise_first < otherwise_last
        && ops[otherwise_first].id == OP(NOP) && otherwise_first + 1 < otherwise_last)
    {
        bool joined = false;
        for (uint32_t j = region->first; j < protected_end; j++)
        {
            if (!s->work) goto refuse;
            --s->work;
            if ((ops[j].flags & PY_COND) && !(ops[j].flags & PY_GEN_SKIP)
                && ops[j].target == protected_end) joined = true;
        }
        if (joined)
        {
            leading_else_marker = otherwise_first;
            ++otherwise_first;
        }
    }
    if (!body.deferred_end && !legacy_tail_end && otherwise_first < otherwise_last)
        if (!py_recover_range(s, &otherwise, index, otherwise_first, otherwise_last, stack, &top, loop, depth + 1) || top) goto refuse;
    if (legacy_else_end > legacy_else_first)
        if (!py_recover_range(s, &otherwise, index, legacy_else_first, legacy_else_end, stack, &top, loop, depth + 1) || top) goto refuse;
    if (!otherwise.first && loop_control == PY_NO_INDEX && loop && loop->form == 1
        && join == loop->exit && end == loop->normal_exit
        && !(body.last && body.last->kind == PS_BREAK))
    {
        if (!py_add_stmt(s, &otherwise, PS_BREAK, NULL, NULL)) goto refuse;
    }
    if (!body.deferred_end && !legacy_tail_end) (void)py_k80_else_tail(s, c, &otherwise, protected_end, normal_end, join, &common, &tail_first, &tail_end); /* K80 */
    if ((c->view.mode == XXBYTE_PYTHON_MODE(3, 11) || c->view.mode == XXBYTE_PYTHON_MODE(3, 12)) && protected_end < normal_end
        && leading_else_marker == PY_NO_INDEX
        && otherwise.first && otherwise.first->kind == PS_PASS && ops[protected_end].id == OP(NOP)
        && body.last && body.last->kind == PS_FOR
        && ((c->view.mode == XXBYTE_PYTHON_MODE(3, 12) && protected_end && ops[protected_end - 1].id == OP(END_FOR))
            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 11) && protected_end && nonjump(ops + protected_end - 1)
                && ops[protected_end - 1].target < protected_end
                && ops[ops[protected_end - 1].target].id == OP(FOR_ITER)
                && ops[ops[protected_end - 1].target].target == protected_end)))
    {
        /* The compiler emits this unprotected loop-exit marker even when the
         * source has no else/pass. Printing it as a pass emits a second NOP.
         * If the join already consumed the marker, the first pass in the
         * remaining suite belongs to the source. */
        otherwise.first = otherwise.first->next;
        if (!otherwise.first) otherwise.last = NULL;
        c->owners[protected_end] = PY_NO_INDEX;
    }
    if (composed && otherwise.first && otherwise.first == otherwise.last && otherwise.first->kind == PS_PASS
        && protected_end + 1 == normal_end && ops[protected_end].id == OP(NOP))
    {
        bool edge = false;
        for (uint32_t pc = body_first; pc < protected_end; pc++)
        {
            if (!s->work) goto refuse;
            --s->work;
            edge |= nonjump(ops + pc) && ops[pc].target == join;
        }
        if (edge) otherwise.first = otherwise.last = NULL;
    }
    if (otherwise.first && otherwise.first->kind == PS_PASS && ops[protected_end].id == OP(NOP)
        && body.last && body.last->kind == PS_FINALLY && c->cleanups)
        for (const exception_handler *h = region->handlers; h; h = h->following)
            if (h->bare)
            {
                py_reason(c->result, ops + protected_end, "bare handler after nested finally retains an unproven else marker");
                goto refuse;
            }
    if (otherwise.first && otherwise.first->kind == PS_PASS && ops[protected_end].id == OP(NOP)
        && body.last && body.last->kind == PS_TRY)
    {
        py_reason(c->result, ops + protected_end, "nested handler exit retains an unproven else marker");
        goto refuse;
    }
    if (otherwise.first && otherwise.first->kind == PS_PASS && protected_end < normal_end
        && ops[protected_end].id == OP(NOP) && body.last && body.last->kind == PS_IF && !body.last->orelse)
    {
        py_stmt *tail = body.last->body;
        while (tail && tail->next) { if (!s->work) goto refuse; --s->work; tail = tail->next; }
        bool marker = false;
        if (tail && tail->kind == PS_RAISE)
            for (uint32_t pc = body_first; pc < protected_end; pc++)
            {
                if (!s->work) goto refuse;
                --s->work;
                marker |= (ops[pc].flags & PY_COND) && ops[pc].target == protected_end;
            }
        if (marker) { otherwise.first = otherwise.first->next; if (!otherwise.first) otherwise.last = NULL; }
    }
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && otherwise.first && otherwise.first == otherwise.last
        && otherwise.first->kind == PS_PASS && !py_k80_return_tail_marker(s, c, region, protected_end))
    {
        py_reason(c->result, ops + protected_end, "protected exit retains an ambiguous empty else block");
        goto refuse;
    }
    /* A literal normal return physically before the handler dispatch belongs
     * inside the try. An else spelling would insert a jump over handlers. */
    uint32_t literal_first = protected_end;
    while (literal_first < normal_end && c->exc_skip[literal_first])
    {
        if (!s->work) goto refuse;
        --s->work;
        ++literal_first;
    }
    bool return_provenance = true;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && otherwise.first && otherwise.first->kind == PS_RETURN)
    {
        py_expr *value = otherwise.first->a;
        xxbyte_python_object_desc vd;
        if (!value || value->kind != PE_CONST
            || xxbyte_python_object_info(s->file, value->object, &vd) != XXBYTE_STATUS_OK)
            return_provenance = false;
        else if (vd.kind != XXBYTE_PYTHON_OBJECT_NONE)
        {
            uint32_t slot = UINT32_MAX;
            for (uint32_t i = 0; i < c->view.metadata.const_count; ++i)
            {
                xxbyte_python_object child;
                if (!s->work) goto refuse;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &child)
                        != XXBYTE_STATUS_OK) goto refuse;
                if (child == value->object) { slot = i; break; }
            }
            if (slot == UINT32_MAX) return_provenance = false;
            for (exception_handler *h = region->handlers; return_provenance && h; h = h->following)
                for (uint32_t j = h->first; return_provenance && j < h->end && j < c->norm.count; ++j)
                {
                    xxbyte_python_object child;
                    xxbyte_python_object_desc hd;
                    if (!s->work) goto refuse;
                    --s->work;
                    if (ops[j].id != OP(LOAD_CONST) || ops[j].arg == slot) continue;
                    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[j].arg, &child)
                            != XXBYTE_STATUS_OK
                        || xxbyte_python_object_info(s->file, child, &hd) != XXBYTE_STATUS_OK) goto refuse;
                    if (hd.kind != XXBYTE_PYTHON_OBJECT_NONE && hd.kind != XXBYTE_PYTHON_OBJECT_CODE
                        && ops[j].arg < slot) return_provenance = false;
                }
        }
    }
    bool literal_return = normal_end == literal_first + 2 && ops[literal_first].id == OP(LOAD_CONST)
        && ops[literal_first + 1].id == OP(RETURN_VALUE);
    bool literal_loop_return = normal_end == literal_first + 3 && loop && loop->form == 1
        && ops[literal_first].id == OP(POP_TOP) && ops[literal_first + 1].id == OP(LOAD_CONST)
        && ops[literal_first + 2].id == OP(RETURN_VALUE);
    if ((c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
            || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && return_provenance))
        && normal_end <= region->dispatch
        && (literal_return || literal_loop_return)
        && otherwise.first && otherwise.first == otherwise.last && otherwise.first->kind == PS_RETURN)
    {
        if (body.last) body.last->next = otherwise.first;
        else body.first = otherwise.first;
        body.last = otherwise.last;
        otherwise.first = otherwise.last = NULL;
    }
    py_handler *handlers = NULL, **link = &handlers;
    bool handlers_terminal = true;
    for (exception_handler *h = region->handlers; h; h = h->following)
    {
        py_handler *out = (py_handler *)xdc_arena_alloc(&s->arena, sizeof(*out));
        py_code suite;
        if (!out) goto refuse;
        memset(out, 0, sizeof(*out));
        part(&suite, c);
        if (composed) suite.region_exit = join;
        suite.suspension_level += h->name ? 2u : 1u;
        suite.expression_base = region->depth + (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) ? 3u : 1u);
        top = 0;
        if (!h->bare)
        {
            py_code type;
            part(&type, c);
            type.expression_base = region->depth + (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10) ? 7u : 2u);
            if (!py_recover_range(s, &type, index, h->type_first, h->type_end, stack, &top, NULL, depth + 1)
                || type.first || top != 1) goto refuse;
            out->type = stack[0];
        }
        out->name = h->name;
        const char *k81 = py_k81_exit(s, c, region, h, join); /* K81 */
        if (k81)
        {
            py_reason(c->result, ops + h->first, k81);
            goto refuse;
        }
        uint32_t suite_end = py_legacy_bare_suite_end(c, h);
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && suite_end > end) suite_end = end;
        if (common && h->pop != PY_NO_INDEX && h->pop != PY_NO_INDEX - 1 && h->tail < h->end)
        {
            bool same = suite_end >= h->tail && suite_end - h->tail >= common;
            for (uint32_t j = 0; same && j < common; j++)
                same = cloned_exit_op(ops + tail_first + j, ops + suite_end - common + j);
            if (same && !py_legacy_proof_handler_return(c, suite_end - common, suite_end))
            {
                claim(c, suite_end - common, suite_end);
                suite_end -= common;
            }
        }
        uint32_t copy_len = 0;
        bool same_copy = suite_end > h->first && nonjump(ops + suite_end - 1)
            && same_exit_sequence(c, ops[suite_end - 1].target, join, &copy_len);
        if (same_copy)
        {
            uint32_t target = ops[suite_end - 1].target, limit = target + copy_len;
            /* A break can jump to the last copy of a with cleanup. The
             * normal loop exit then contains a clone of the statements
             * after the with. Keep the continuation selected by the
             * enclosing manager, even when both exits end identically. */
            for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
                if (r->active && r->with && r->body_end == target
                    && r->after >= target && r->after < limit) limit = r->after;
            claim(c, target, limit);
        }
        /* A restored retry handler can reach the loop header directly.
         * The compiler also leaves an unreachable latch in 3.8/3.9. */
        bool retry_exit = loop && suite_end > h->first && suite_end - 1 == h->tail
            && ops[h->tail].target == loop->header && h->pop < h->tail && h->pop + 1 == h->tail
            && ((c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && loop->form == 3 && h->tail == loop->latch)
                || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 8) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9)
                    && loop->form == 2 && region->first == loop->header && region->after == loop->latch
                    && region->dispatch && ops[region->dispatch - 1].id == OP(RETURN_VALUE)));
        if (same_copy || (suite_end > h->first && nonjump(ops + suite_end - 1)
            && (ops[suite_end - 1].target == join || retry_exit
                || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && loop && loop->form == 3
                    && ops[suite_end - 1].target == loop->latch)
                || (c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && loop && loop->form == 1
                    && join == loop->exit && ops[suite_end - 1].target == loop->header
                    && handler_for_header(c, loop->header, c->norm.ops[loop->header].target))
                || py_k69_same_label(c, ops[suite_end - 1].target, join)
                || py_k77_same_exit(c, suite_end - 1, join) /* K77 */
                || py_k81_same_label(c, region, ops[suite_end - 1].target, join) /* K81 */ || py_k92_same_label(c, ops[suite_end - 1].target, join) /* K92 */ || (py_cleanup_continuation(c, join)
                && py_cleanup_continuation(c, ops[suite_end - 1].target)))))
        {
            if (py_k77_unthreaded_exit(s, c, suite_end - 1, join)) /* K77 */
            {
                py_reason(c->result, ops + suite_end - 1, "legacy handler exit names an unconditional jump that the peephole pass threads");
                goto refuse;
            }
            if (py_exception_loop_exit(c, loop, suite_end - 1))
                c->exc_skip[suite_end - 1] = 0;
            else
            {
                claim(c, suite_end - 1, suite_end);
                --suite_end;
            }
        }
        top = 0;
        if (h->effectful_tail && h->tail != PY_NO_INDEX && h->tail != PY_NO_INDEX - 1 && suite_end > h->tail)
        {
            if (py_legacy_protected_return(s, c, loop, h->tail, suite_end)
                || (py_bare_handler_return_tail(s, c, region, h) && suite_end == h->end))
            {
                claim(c, h->tail, h->tail + 2);
                h->effectful_tail = false;
            }
            else if (handler_outer_clone(s, c, region, h, suite_end)) { }
            else if (class_static_tail(s, c, h, suite_end)) { }
            else if (modern_handler_pending_reraise(s, c, h, suite_end)) { }
            else if (legacy_handler_implicit_tail(s, c, region, h, suite_end)) { }
            else
            {
                py_reason(c->result, ops + h->tail, "effectful continuation after restoring exception state is not factored");
                goto refuse;
            }
        }
        { bool rec = py_recover_range(s, &suite, index, h->first, suite_end, stack, &top, loop, depth + 1);
          if (!rec || top) goto refuse; }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && suite.deferred_end > suite.deferred_first)
        {
            py_code deferred;
            part(&deferred, c);
            top = 0;
            /* The inner handler claimed this continuation while factoring
             * its copied tail. Replay the original instructions here, just
             * as for an immediate continuation, so a bare raise after
             * POP_EXCEPT remains in the outer handler. */
            for (uint32_t j = suite.deferred_first; j < suite.deferred_end; ++j) c->exc_skip[j] = 0;
            if (!py_recover_range(s, &deferred, index, suite.deferred_first, suite.deferred_end, stack, &top, loop, depth + 1) || top) goto refuse;
            return_tail(s, c, &deferred.first, 0);
            deferred.last = NULL;
            for (py_stmt *tail = deferred.first; tail; tail = tail->next) deferred.last = tail;
            if (deferred.first)
            {
                if (suite.last) suite.last->next = deferred.first;
                else suite.first = deferred.first;
                suite.last = deferred.last;
            }
            if (deferred.seen_return)
            {
                suite.seen_return = true;
                suite.return_value = deferred.return_value;
            }
            suite.deferred_first = suite.deferred_end = 0;
        }
        /* Clearing an exception binding also precedes an explicit bare
         * return. Only discard None when falling through this try would
         * itself leave the function. */
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && h->name && !loop && join == c->norm.count)
        {
            return_tail(s, c, &suite.first, 0);
            suite.last = NULL;
            for (py_stmt *tail = suite.first; tail; tail = tail->next) suite.last = tail;
        }
        if (!py_legacy_terminal_suite(s, c, &suite, h, region->dispatch)) goto refuse;
        if (!py_legacy_protected_trim(s, c, &suite, loop, region, end)) goto refuse;
        /* A module or class body cannot spell its RETURN None. Inside a loop
         * that return leaves the loop: it is a source break whose loop exit is
         * the implicit module return, so spell the inlined exit as `break`. */
        if (loop && !(c->view.metadata.flags & 1u) && suite.seen_return && suite.return_value)
        {
            xxbyte_python_object_desc d;
            if (suite.return_value->kind != PE_CONST
                || xxbyte_python_object_info(s->file, suite.return_value->object, &d) != XXBYTE_STATUS_OK
                || d.kind != XXBYTE_PYTHON_OBJECT_NONE
                || !py_add_stmt(s, &suite, PS_BREAK, NULL, NULL))
            {
                py_reason(c->result, ops + h->first, "handler leaves an enclosing loop through the implicit module return");
                goto refuse;
            }
        }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 8) && c->view.mode < XXBYTE_PYTHON_MODE(3, 10)
            && loop && suite.last && suite.last->kind == PS_CONTINUE
            && h->end < c->norm.count && (ops[h->end].id == OP(RERAISE) || (h->name && py_k92_restore_last(s, c, h->end))) /* K92 */
            && !py_legacy_provenance_within(c, h->first, h->end)) /* K63: the epilogue behind an explicit continue is proven later */
        {
            py_reason(c->result, ops + h->first, "legacy handler latch may be a threaded else exit without explicit continue cleanup");
            goto refuse;
        }
        handlers_terminal &= suite.seen_return;
        out->body = suite.first;
        if (!py_k68_handler_exit(s, c, out, h)) goto refuse;
        *link = out;
        link = &out->next;
    }
    if (!py_legacy_protected_trim(s, c, &body, loop, region, end)) goto refuse;
    py_stmt *st = append_try(s, c);
    if (!st) goto refuse;
    st->body = body.first;
    st->orelse = otherwise.first;
    st->handlers = handlers;
    if (!py_table_region_try(s, c, st, region, NULL)) goto refuse;
    if (composed == 3) st->flags |= 4;
    if (literal_tail) st->flags |= 8;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && first == region->first)
        st->flags |= ops[first].id != OP(NOP) ? 1u : 0x10u;
    /* A forever loop keeps its own line on the latch. A try with
     * a single NOP directly before it needs an inline pass. A for
     * loop instead gives the pass line to the latch itself. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && loop && loop->form == 3 && first + 1 == loop->latch
        && first == region->first && region->protected_end == first + 1 && ops[first].id == OP(NOP)
        && st->body && st->body->kind == PS_PASS && !st->body->next
        && c->owners[first] == st->body->identity) st->flags |= 1u;
    if (leading_else_marker != PY_NO_INDEX)
    {
        c->owners[leading_else_marker] = st->identity;
        c->edges[leading_else_marker] = (py_edge_annotation){PY_EDGE_NONE, PY_NO_INDEX, PY_NO_INDEX};
    }
    for (uint32_t i = first; i < body_first; i++) if (!c->owners[i]) c->owners[i] = st->identity;
    if (!common && handlers_terminal && (nested_try(s, otherwise.first, 0) || sequential_context))
    {
        bool sequential = sequential_context;
        for (py_try_region *r = c->tries; r; r = r->next)
            sequential |= r != region && r->first >= protected_end && r->first < region->dispatch && r->dispatch > region->dispatch;
        if (sequential)
        {
            st->orelse = NULL;
            st->next = otherwise.first;
            if (otherwise.last) c->last = otherwise.last;
            c->seen_return = otherwise.seen_return;
            c->return_value = otherwise.return_value;
        }
    }
    if (common)
    {
        bool enclosing = false;
        for (py_try_region *r = c->tries; r; r = r->next) enclosing |= r != region && r->active;
        if (enclosing) c->deferred_first = tail_first, c->deferred_end = tail_end;
        else
        {
            top = 0;
            for (uint32_t i = tail_first; i < tail_end; i++) c->exc_skip[i] = 0;
            if (!py_recover_range(s, &continuation, index, tail_first, tail_end, stack, &top, loop, depth + 1) || top) goto refuse;
            st->next = continuation.first;
            if (continuation.last) c->last = continuation.last;
            c->seen_return = continuation.seen_return;
            c->return_value = continuation.return_value;
        }
    }
    if (loop_control != PY_NO_INDEX)
    {
        if (!py_exception_loop_latch(c, loop, loop_control)) goto refuse;
        if (region->after < end && !py_legacy_protected_loop_tail(c, loop, region->dispatch, region->after)
            && !py_k93_loop_tail(s, c, loop, region->dispatch, region->after) /* K93 */
            && !py_k78_return_loop_tail(s, c, region, loop) && !py_k82_threaded_try(s, c, region, loop, end)) /* K82 */
        {
            py_stmt *continued = py_add_stmt(s, &body, PS_CONTINUE, NULL, NULL);
            if (!continued) goto refuse;
            st->body = body.first;
            c->owners[loop_control] = continued->identity;
            c->edges[loop_control] = (py_edge_annotation){PY_EDGE_CONTINUE, ops[loop_control].target, continued->identity};
        }
    }
    if (!py_k78_handler_tails(s, c, st, region, loop)) goto refuse;
    /* The out-of-line handlers have already been recovered. They can occur
     * later in the enclosing physical instruction range. */
    for (exception_handler *h = region->handlers; h; h = h->following)
    {
        uint32_t skip_end = h->next;
        if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && skip_end > end) skip_end = (uint32_t)end;
        for (uint32_t i = h->type_first; i < skip_end; i++) c->exc_skip[i] = 1;
    }
    *after = early_outer ? end : join > end && join == c->region_exit ? end : join;
    region->active = false;
    return 1;
refuse:
    region->active = false;
    py_reason(c->result, ops + first, "try/except region, exit continuation or exact handler cleanup is not proven");
    return -1;
}

static bool factor_expr_same(const py_expr *a, const py_expr *b, unsigned depth)
{
    if (a == b) return true;
    if (!a || !b || depth > 16 || a->kind != b->kind || a->flags != b->flags || a->arg != b->arg
        || a->count != b->count) return false;
    switch (a->kind)
    {
    case PE_NAME:
        return a->text && b->text && !strcmp(a->text, b->text);
    case PE_CONST:
        return a->object == b->object;
    case PE_ATTR:
        return a->text && b->text && !strcmp(a->text, b->text) && factor_expr_same(a->a, b->a, depth + 1);
    case PE_SUB:
        return factor_expr_same(a->a, b->a, depth + 1) && factor_expr_same(a->b, b->b, depth + 1);
    default:
        return false;
    }
}
static bool factor_assign_same(const py_stmt *a, const py_stmt *b)
{
    return a && b && a->kind == PS_ASSIGN && b->kind == PS_ASSIGN && !a->flags && !b->flags
        && !a->body && !b->body && !a->orelse && !b->orelse && !a->handlers && !b->handlers
        && !a->finalbody && !b->finalbody && factor_expr_same(a->a, b->a, 0)
        && factor_expr_same(a->b, b->b, 0);
}
static bool factor_none_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    if (!st || st->kind != PS_RETURN) return false;
    if (!st->a) return true;
    if (st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, "None")) return true;
    return st->a->kind == PE_CONST
        && xxbyte_python_object_info(s->file, st->a->object, &d) == XXBYTE_STATUS_OK
        && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
void py_exc_factor_if_try_none(py_source *s, py_code *c)
{
    if (!s || !c || !c->first) return;
    py_stmt *first = c->first, *second = first->next;
    if (first->kind != PS_IF || first->flags || first->orelse || !first->body
        || !second || second->kind != PS_TRY || (second->flags & 2u) || second->finalbody || second->next
        || !second->handlers || second->handlers->next || second->handlers->type || second->handlers->name
        || !second->body || !second->orelse || second->orelse->next) return;
    py_stmt *items[5];
    size_t count = 0;
    for (py_stmt *st = first->body; st; st = st->next)
    {
        if (count == 5) return;
        items[count++] = st;
    }
    /* [.., assign, tail-assign, return None]. */
    if (count < 3) return;
    py_stmt *prev = items[count - 3], *tail = items[count - 2], *ret = items[count - 1];
    if (prev->next != tail || tail->next != ret || ret->next
        || !factor_assign_same(tail, second->orelse) || !factor_none_return(s, ret)) return;
    py_handler *h = second->handlers;
    if (!h->body) return;
    py_stmt *hlast = h->body;
    while (hlast->next) hlast = hlast->next;
    if (hlast->kind == PS_RETURN || hlast->kind == PS_RAISE) return;
    /* Rewrite: if C: A else: try/except (with handler return) / tail. */
    prev->next = NULL;
    tail->next = NULL;
    ret->next = NULL;
    hlast->next = ret;
    second->orelse = NULL;
    first->orelse = second;
    first->next = tail;
    tail->next = NULL;
    c->last = tail;
}
