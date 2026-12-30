/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_k74.h"
#include "xxdecompiler_python_k83.h"
#include "xxdecompiler_python_k89.h"
#include "xxdecompiler_python_k42.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
typedef struct flow
{
    py_value *states, *scratch;
    int32_t *depths;
    uint8_t *pending;
    size_t blocks, width;
    uint64_t work;
} flow;
static bool merge(flow *f, size_t block, const py_value *stack, size_t depth, xxdecompiler_unit_code_result *r)
{
    py_value *dest = f->states + block * f->width;
    if (f->depths[block] < 0)
    {
        f->depths[block] = (int32_t)depth;
        memcpy(dest, stack, depth * sizeof(*dest));
        f->pending[block] = 1;
        return true;
    }
    if ((size_t)f->depths[block] != depth)
    {
        py_reason(r, NULL, "stack depth differs at control-flow join");
        return false;
    }
    for (size_t i = 0; i < depth; i++)
    {
        if (dest[i].identity == stack[i].identity)
            continue;
        if (dest[i].type != stack[i].type
            && !((dest[i].type == PY_VALUE || dest[i].type == PY_ITERATOR)
                && (stack[i].type == PY_VALUE || stack[i].type == PY_ITERATOR)))
        {
            py_reason(r, NULL, "incompatible stack types at control-flow join");
            return false;
        }
        /* Stable path-dependent phi, never expression text equality. */
        uint64_t phi = UINT64_C(0x10000000000) + block * f->width + i;
        if (dest[i].identity != phi)
        {
            dest[i].identity = phi;
            if (dest[i].type != stack[i].type) dest[i].type = PY_VALUE;
            f->pending[block] = 1;
        }
    }
    return true;
}
/* 3.11-3.13 compiler stackdepth over the final CFG plus exception table
 * handler entries. Compiler handler targets are reached from setup pseudo
 * instructions, even when the protected body has no raising instruction;
 * the table records each target's entry depth. */
static bool py_exception_stacksize311(const xxbyte_python_code_view *v, const py_norm *n,
    const py_cfg *g, xdc_arena *a)
{
    if (v->mode < XXBYTE_PYTHON_MODE(3, 11) || v->mode > XXBYTE_PYTHON_MODE(3, 13)
        || !g->exception_count) return false;
    size_t blocks = g->normal.count;
    if (!blocks || blocks > 100000) return false;
    int32_t *depths = (int32_t *)xdc_arena_alloc(a, blocks * sizeof(*depths));
    uint8_t *pending = (uint8_t *)xdc_arena_alloc(a, blocks);
    if (!depths || !pending) return false;
    for (size_t b = 0; b < blocks; b++) depths[b] = -1;
    memset(pending, 0, blocks);
    size_t peak = 0;
    int32_t entry_depth = !n->generator && (v->metadata.flags & (0x20u | 0x80u | 0x200u)) ? 1 : 0;
    depths[0] = entry_depth; pending[0] = 1;
    if ((size_t)entry_depth > peak) peak = (size_t)entry_depth;
    for (size_t j = 0; j < g->exception_count; j++)
    {
        const py_exception *x = g->exceptions + j;
        if (x->target >= n->count) return false;
        size_t tb = g->block_at[x->target];
        if (tb >= blocks) return false;
        int32_t hd = (int32_t)(x->depth + x->lasti + x->handler_items);
        if (hd < 0 || hd >= 4096) return false;
        if (depths[tb] >= 0 && depths[tb] != hd) return false;
        if (depths[tb] < 0) { depths[tb] = hd; pending[tb] = 1; }
        if ((size_t)hd > peak) peak = (size_t)hd;
    }
    for (size_t j = 0; j < g->exception_count; j++)
    {
        const py_exception *x = g->exceptions + j;
        if (!x->lasti || x->first >= n->count || n->ops[x->first].id != OP(PUSH_EXC_INFO)) continue;
        size_t tb = g->block_at[x->first];
        if (tb >= blocks || g->blocks[tb].first != x->first) continue;
        int32_t hd = (int32_t)x->depth;
        if (hd < 0 || hd >= 4096) return false;
        if (depths[tb] >= 0 && depths[tb] != hd) return false;
        if (depths[tb] < 0) { depths[tb] = hd; pending[tb] = 1; }
        if ((size_t)hd > peak) peak = (size_t)hd;
    }
    uint64_t work = 0;
    bool progress = true;
    while (progress)
    {
        progress = false;
        for (size_t b = 0; b < blocks; b++) if (pending[b])
        {
            pending[b] = 0; progress = true;
            int32_t depth = depths[b];
            const py_block *blk = g->blocks + b;
            bool fall = true;
            for (uint32_t i = blk->first; i < blk->end; i++)
            {
                if (++work > UINT64_C(8388608)) return false;
                const py_op *p = n->ops + i;
                xxbyte_python_stack_info e, t;
                /* Both halves of a normalized superinstruction refer to
                 * the same raw stack effect. Replay that effect once. */
                if ((p->flags & PY_RELEASE_SPLIT) && i && n->ops[i - 1].offset == p->offset) continue;
                if (xxbyte_python_stack_effect(v->mode, &p->raw, 0, &e) != XXBYTE_STATUS_OK) return false;
                int64_t pre = depth;
                int64_t next = pre + e.net;
                if (pre < 0 || next < 0 || next >= 4096) return false;
                if ((size_t)next > peak) peak = (size_t)next;
                if (p->flags & PY_JUMP)
                {
                    if (xxbyte_python_stack_effect(v->mode, &p->raw, 1, &t) != XXBYTE_STATUS_OK) return false;
                    int64_t td = pre + t.net;
                    if (td < 0 || td >= 4096 || p->target >= n->count) return false;
                    if ((size_t)td > peak) peak = (size_t)td;
                    size_t tb = g->block_at[p->target];
                    if (tb >= blocks) return false;
                    if (depths[tb] >= 0 && depths[tb] != td) return false;
                    if (depths[tb] < 0) { depths[tb] = (int32_t)td; pending[tb] = 1; }
                    if (!(p->flags & PY_COND)) fall = false;
                }
                if (p->flags & PY_STOP) fall = false;
                depth = (int32_t)next;
                if (!fall) break;
            }
            if (fall && b + 1 < blocks)
            {
                if (depths[b + 1] >= 0 && depths[b + 1] != depth) return false;
                if (depths[b + 1] < 0) { depths[b + 1] = depth; pending[b + 1] = 1; }
            }
        }
    }
    return peak == (size_t)v->metadata.stacksize;
}
bool py_dataflow(const xxbyte_python_code_view *v, const py_norm *n, const py_cfg *g, xdc_arena *a, xxdecompiler_unit_code_result *r)
{
    flow f = { 0 };
    size_t pending = 1, maximum = 0, literal_maximum = 0;
    f.width = (size_t)v->metadata.stacksize + 2;
    f.blocks = g->normal.count;
    if (f.width > PY_MAX_STACK)
    {
        py_reason(r, NULL, "typed stack exceeds 4096 slot limit");
        return false;
    }
    f.states = (py_value *)xdc_arena_alloc(a, f.blocks * f.width * sizeof(py_value));
    f.scratch = (py_value *)xdc_arena_alloc(a, f.width * 2 * sizeof(py_value));
    f.depths = (int32_t *)xdc_arena_alloc(a, f.blocks * sizeof(int32_t));
    f.pending = (uint8_t *)xdc_arena_alloc(a, f.blocks);
    if (!f.states || !f.scratch || !f.depths || !f.pending)
    {
        py_reason(r, NULL, "typed flow allocation limit");
        return false;
    }
    memset(f.pending, 0, f.blocks);
    for (size_t i = 0; i < f.blocks; i++)
        f.depths[i] = -1;
    f.depths[0] = !n->generator && (v->metadata.flags & (0x20u | 0x80u | 0x200u)) ? 1 : 0;
    if (f.depths[0])
        f.states[0] = (py_value) { UINT64_C(0x30000000000), 0, PY_VALUE };
    f.pending[0] = 1;
    if (n->generator) maximum = v->mode >= XXBYTE_PYTHON_MODE(3, 12)
        ? (v->metadata.stacksize < 2 ? (size_t)v->metadata.stacksize : 2) : 1;
    while (pending)
    {
        pending = 0;
        for (size_t b = 0; b < f.blocks; b++)
            if (f.pending[b])
            {
                size_t depth = (size_t)f.depths[b];
                py_value *s = f.scratch;
                f.pending[b] = 0;
                memcpy(s, f.states + b * f.width, depth * sizeof(*s));
                for (uint32_t i = g->blocks[b].first; i < g->blocks[b].end; i++)
                {
                    const py_op *p = n->ops + i;
                    xxbyte_python_stack_info effect;
                    if (++f.work > UINT64_C(8388608))
                    {
                        py_reason(r, p, "typed flow work limit");
                        return false;
                    }
                    if (p->id == OP(RETURN_VALUE) && depth != 1
                        && !(depth > 1 && (py_legacy_iterator_prefix(v, n, s, depth - 1)
                            || py_legacy_cleanup_return(v, n, i, s, depth - 1)
                            || py_legacy_handler_return(v, n, i, s, depth - 1))))
                    {
                        py_reason(r, p, "return retains an unproven stack or handler state");
                        return false;
                    }
                    if (p->id == OP(RETURN_VALUE) && depth > 1 && py_legacy_iterator_prefix(v, n, s, depth - 1))
                        n->ops[0].flags |= PY_LEGACY_RECOVERED;
                    /* RETURN_CONST is expanded into two semantic operations. */
                    if (py_legacy_cleanup_effect(n, i, &effect))
                    {
                        if (effect.net < 0 && (!depth || s[depth - 1].type != PY_WITH_EXIT))
                        {
                            py_reason(r, p, "legacy manager normal exit has no exact exit slot");
                            return false;
                        }
                    }
                    else if (p->flags & (PY_GEN_SKIP | PY_GEN_EXPR))
                    {
                        memset(&effect, 0, sizeof(effect));
                        effect.minimum_depth = (p->flags & PY_GEN_EXPR) ? 1 : 0;
                        effect.net = (p->flags & PY_ASYNC_FOR) ? 1 : 0;
                        if ((p->flags & PY_ASYNC_FOR) && v->mode >= XXBYTE_PYTHON_MODE(3, 11) && p->arg != depth)
                        {
                            py_reason(r, p, "async iteration exception depth differs from the iterator prefix");
                            return false;
                        }
                        if ((p->flags & PY_GEN_EXPR) && p->gen_depth && p->gen_depth != depth + 1 + ((p->flags & PY_ASYNC_FOR) != 0))
                        {
                            py_reason(r, p, "suspension depth differs from the proven protocol");
                            return false;
                        }
                        if ((p->flags & PY_GEN_EXPR) && p->id != OP(YIELD_VALUE))
                        {
                            size_t peak = depth + (v->mode >= XXBYTE_PYTHON_MODE(3, 12) ? 2 : 1) + ((p->flags & PY_ASYNC_FOR) != 0);
                            if ((p->flags & PY_ASYNC_FOR) && v->mode == XXBYTE_PYTHON_MODE(3, 10)) peak = depth + 6;
                            /* K89: the 3.8/3.9 END_ASYNC_FOR handler (SETUP_FINALLY) enters six slots above the iterator depth
                             * (only for a loop whose latch the compiler placed in front of END_ASYNC_FOR). */
                            if ((p->flags & PY_ASYNC_FOR) && (v->mode == XXBYTE_PYTHON_MODE(3, 8) || v->mode == XXBYTE_PYTHON_MODE(3, 9))
                                && py_k89_async_latch(n, i)) peak = depth + 6;
                            /* K83: the 3.7 StopAsyncIteration handler enters six slots above the
                             * iterator depth and loads two more (DUP_TOP, LOAD_GLOBAL). */
                            if ((p->flags & PY_ASYNC_FOR) && v->mode == XXBYTE_PYTHON_MODE(3, 7)) peak = depth + 8;
                            if (peak > maximum) maximum = peak;
                        }
                    }
                    else if (p->flags & PY_LEGACY_LOOP)
                    {
                        memset(&effect, 0, sizeof(effect));
                        effect.net = (p->id == OP(POP_TOP) ? -1 : 0) - (int64_t)py_k74_drop(n, i); /* K74: replayed unwind */
                        effect.minimum_depth = effect.net < 0 ? (uint64_t)-effect.net : 0;
                        if ((p->raw.id == OP(SETUP_LOOP) || p->raw.id == OP(POP_BLOCK)) && depth
                            && !py_legacy_iterator_prefix(v, n, s, depth)
                            && !py_history55_prefix(v, n, g, i, s, depth, &f.work))
                        {
                            py_reason(r, p, "legacy loop has an unsupported live stack prefix");
                            return false;
                        }
                        if ((p->raw.id == OP(SETUP_LOOP) || p->raw.id == OP(POP_BLOCK)) && depth)
                            n->ops[0].flags |= PY_LEGACY_RECOVERED;
                    }
                    else if (p->raw.id == OP(RETURN_CONST))
                    {
                        memset(&effect, 0, sizeof(effect));
                        effect.net = p->id == OP(LOAD_CONST) ? 1 : -1;
                        effect.minimum_depth = effect.net < 0 ? 1 : 0;
                    }
                    else if (p->flags & PY_RELEASE_SPLIT)
                    {
                        memset(&effect, 0, sizeof(effect));
                        effect.net = p->id == OP(LOAD_FAST) ? 1 : -1;
                        effect.minimum_depth = effect.net < 0 ? 1 : 0;
                    }
                    else if (py314_with_effect(p, &effect)) {}
                    else if (xxbyte_python_stack_effect(v->mode, &p->raw, 0, &effect) != XXBYTE_STATUS_OK)
                    {
                        py_reason(r, p, "raw stack effect unavailable");
                        return false;
                    }
                    if (effect.minimum_depth > depth || (int64_t)depth + effect.net < 0
                        || (int64_t)depth + effect.net
                            > (int64_t)v->metadata.stacksize + (p->raw.id == OP(RETURN_CONST) && p->id == OP(LOAD_CONST)))
                    {
                        py_reason(r, p, "typed stack underflow or stacksize exceeded");
                        if (!g->exception_count && !(v->metadata.flags & (0x20u | 0x80u | 0x200u)))
                            r->outcome = XXDECOMPILER_CODE_FAILED;
                        return false;
                    }
                    /* Exceptional edges unwind the prefix and push handler state.
                     * Entries remain ordered and separate from normal edges. */
                    for (size_t e = 0; e < g->exception_count; e++)
                    {
                        if (++f.work > UINT64_C(8388608))
                        {
                            py_reason(r, p, "exception dataflow work limit");
                            return false;
                        }
                        const py_exception *x = g->exceptions + e;
                        py_value *h = f.scratch + f.width;
                        /* PUSH_EXC_INFO cannot raise. Its table interval starts
                         * before it installs the saved exception slot, so an
                         * edge from its incoming stack would invent a state
                         * that cannot reach the unwind epilogue. */
                        if (i < x->first || i >= x->end || p->id == OP(PUSH_EXC_INFO))
                            continue;
                        if (x->depth > depth)
                        {
                            py_reason(r, p, "exception unwind depth exceeds incoming stack");
                            return false;
                        }
                        memcpy(h, s, x->depth * sizeof(*h));
                        size_t hd = x->depth;
                        if (x->lasti)
                            h[hd++] = (py_value) { UINT64_C(0x20000000000) + e * 16, (uint32_t)i, PY_LASTI };
                        for (uint32_t item = 0; item < x->handler_items; item++)
                            h[hd++] = (py_value) { UINT64_C(0x20000000001) + e * 16 + item, (uint32_t)i,
                                x->handler_items == 6 && item < 3 ? PY_EXCEPTION_SAVED : PY_EXCEPTION };
                        if (hd > maximum) maximum = hd;
                        if (!merge(&f, g->block_at[x->target], h, hd, r))
                            return false;
                    }
                    size_t next = (size_t)((int64_t)depth + effect.net);
                    if (p->id == OP(STORE_FAST) && depth && s[depth - 1].type == PY_COMP_SAVE)
                        n->ops[i].input_restore = true;
                    if (n->legacy_literal_peaks && n->legacy_literal_peaks[i]
                        && depth + n->legacy_literal_peaks[i] > literal_maximum)
                        literal_maximum = depth + n->legacy_literal_peaks[i];
                    if (p->raw.id != OP(RETURN_CONST) && next > maximum)
                        maximum = next;
                    if (effect.permutation != XXBYTE_PYTHON_PERM_NONE)
                    {
                        py_value *copy = f.scratch + f.width;
                        memcpy(copy, s, depth * sizeof(*s));
                        for (size_t j = 0; j < next; j++)
                        {
                            uint64_t source;
                            if (xxbyte_python_stack_source(&effect, next - 1 - j, &source) != XXBYTE_STATUS_OK || source >= depth)
                            {
                                py_reason(r, p, "invalid symbolic stack permutation");
                                return false;
                            }
                            s[j] = copy[depth - 1 - (size_t)source];
                        }
                    }
                    else
                    {
                        size_t produced = (size_t)((int64_t)effect.minimum_depth + effect.net);
                        if (p->id == OP(FOR_ITER) || p->id == OP(IMPORT_FROM))
                            produced = 1;
                        if (p->id == OP(CHECK_EXC_MATCH) || p->id == OP(WITH_EXCEPT_START) || p->id == OP(GET_ANEXT)) produced = 1;
                        if (p->id == OP(LIST_APPEND) || p->id == OP(SET_ADD) || p->id == OP(MAP_ADD) || p->id == OP(LIST_EXTEND)
                            || p->id == OP(SET_UPDATE) || p->id == OP(DICT_UPDATE) || p->id == OP(DICT_MERGE))
                            produced = 0;
                        if (produced > next)
                            produced = next;
                        for (size_t j = next - produced; j < next; j++)
                            s[j] = (py_value) { ((uint64_t)i << 14) + (next - 1 - j) + 1, i, PY_VALUE };
                        if (next && p->id == OP(PUSH_NULL))
                            s[next - 1].type = PY_NULL_VALUE;
                        if (next >= 2 && (p->flags & PY_NULL))
                            s[next - (v->mode == XXBYTE_PYTHON_MODE(3, 14) ? 1 : 2)].type = PY_NULL_VALUE;
                        if (next >= 2 && (p->flags & PY_METHOD))
                            s[next - 2].type = PY_METHOD_VALUE;
                        if (next && (p->id == OP(GET_ITER) || (p->id == OP(GET_AITER) && v->mode <= XXBYTE_PYTHON_MODE(3, 7)))) /* K83 */
                            s[next - 1].type = PY_ITERATOR;
                        if (next >= 2 && (p->id == OP(BEFORE_WITH) || p->id == OP(BEFORE_ASYNC_WITH) || p->id == OP(SETUP_WITH)))
                            s[next - 2].type = PY_WITH_EXIT;
                        if (next && p->id == OP(LOAD_CLOSURE))
                            s[next - 1].type = PY_CELL;
                        if (next && p->id == OP(LOAD_FAST_AND_CLEAR))
                            s[next - 1].type = PY_COMP_SAVE;
                        if (p->id == OP(PUSH_EXC_INFO))
                        {
                            /* The old handled exception is below the current
                             * exception. It survives until POP_EXCEPT. */
                            s[next - 2].type = PY_EXCEPTION_SAVED;
                            s[next - 1].type = PY_EXCEPTION;
                        }
                    }
                    if (i + 1 == g->blocks[b].end && (p->flags & PY_JUMP))
                    {
                        xxbyte_python_stack_info taken;
                        py_value *jump = f.scratch + f.width;
                        /* Edge effects can differ (FOR_ITER, SEND). Preserve the
                         * pre-edge prefix and create identities for taken outputs. */
                        bool available = true;
                        if (p->flags & PY_ASYNC_FOR) memset(&taken, 0, sizeof(taken)), taken.minimum_depth = 1, taken.net = -1;
                        else available = xxbyte_python_stack_effect(v->mode, &p->raw, 1, &taken) == XXBYTE_STATUS_OK;
                        if (!available || taken.minimum_depth > depth
                            || (int64_t)depth + taken.net < 0 || (int64_t)depth + taken.net >= (int64_t)f.width)
                        {
                            py_reason(r, p, "invalid taken-edge stack effect");
                            return false;
                        }
                        size_t jd = (size_t)((int64_t)depth + taken.net);
                        if (py_k74_exit(n, (uint32_t)i) == 1) jd = next; /* K74: the unwind precedes the transfer */
                        memcpy(jump, s, (jd < next ? jd : next) * sizeof(*jump));
                        for (size_t j = next; j < jd; j++)
                            jump[j] = (py_value) { ((uint64_t)i << 14) + PY_MAX_STACK + j + 1, i, PY_VALUE };
                        if (!merge(&f, g->block_at[p->target], jump, jd, r))
                            return false;
                    }
                    depth = next;
                }
                const py_op *last = n->ops + g->blocks[b].end - 1;
                if (!(last->flags & PY_STOP) && (!(last->flags & PY_JUMP) || (last->flags & PY_COND)) && b + 1 < f.blocks)
                    if (!merge(&f, b + 1, s, depth, r))
                        return false;
            }
        for (size_t b = 0; b < f.blocks; b++)
            pending += f.pending[b] != 0;
    }
    if (py_legacy_cleanup_regions(n) && !py_legacy_cleanup_stacksize(v, n, a))
    {
        py_reason(r, NULL, "legacy shared cleanup compiler stacksize is not proven");
        return false;
    }
    if (literal_maximum > maximum)
    {
        maximum = literal_maximum;
        n->ops[0].flags |= PY_LEGACY_RECOVERED;
    }
    for (size_t b = 0; b < f.blocks; b++) g->flow_reachable[b] = f.depths[b] >= 0;
    memcpy(g->input_depths, f.depths, f.blocks * sizeof(*f.depths));
    if (g->exception_count && (n->generator || !(v->metadata.flags & (0x20u | 0x80u | 0x200u))) && maximum != (size_t)v->metadata.stacksize
        && !py_legacy_handler_stacksize(v, n, a) && !py_legacy_cleanup_stacksize(v, n, a)
        && !py_legacy_literal_handler_stacksize(v, n, a)
        && !py_exception_stacksize311(v, n, g, a))
    {
        py_reason(r, NULL, "exception stacksize retains unproven optimizer history");
        return false;
    }
    if (!g->exception_count && (n->generator || !(v->metadata.flags & (0x20u | 0x80u | 0x200u)))
        && (maximum > (size_t)v->metadata.stacksize || (maximum < (size_t)v->metadata.stacksize
            && !(v->mode == XXBYTE_PYTHON_MODE(3, 13) && maximum == 0 && v->metadata.stacksize == 1)))
        && !py_k83_async_stacksize(v, n, a, &f.work)) /* K83 */
    {
        py_reason(r, NULL, "stacksize retains optimizer history; source shape is ambiguous");
        return false;
    }
    return true;
}

static bool call_constant_slot(const py_code *c, const py_expr *e, uint32_t *slot)
{
    if (!e || e->kind != PE_CONST || e->first_op >= c->norm.count) return false;
    const py_op *op = c->norm.ops + e->first_op;
    if (op->id != OP(LOAD_CONST) || op->arg >= c->view.metadata.const_count) return false;
    *slot = op->arg;
    return true;
}
static int keyword_constants_before(py_source *s, py_code *c, const py_expr *e,
    uint32_t limit, bool *any, unsigned depth)
{
    if (!e) return 1;
    if (depth > 64) return -1;
    if (!s->work) return -1;
    --s->work;
    if (e->kind == PE_CONST)
    {
        uint32_t slot = 0;
        int found = py_shape_constant_slot(s, c, e->object, &slot);
        if (found < 0) return -1;
        if (!found || slot >= limit) return 0;
        *any = true;
        return 1;
    }
    if (e->kind == PE_FUNCTION || e->kind == PE_ANNOTATION || e->kind == PE_COMPREHENSION) return 1;
    if (e->object)
    {
        uint32_t slot = 0;
        int found = py_shape_constant_slot(s, c, e->object, &slot);
        if (found < 0) return -1;
        if (found && slot >= limit) return 0;
    }
    int sub = keyword_constants_before(s, c, e->a, limit, any, depth + 1);
    if (sub <= 0) return sub;
    sub = keyword_constants_before(s, c, e->b, limit, any, depth + 1);
    if (sub <= 0) return sub;
    sub = keyword_constants_before(s, c, e->c, limit, any, depth + 1);
    if (sub <= 0) return sub;
    for (size_t i = 0; i < e->count; ++i)
    {
        sub = keyword_constants_before(s, c, e->items[i], limit, any, depth + 1);
        if (sub <= 0) return sub;
    }
    return 1;
}
/* 3.10-3.13 peephole-folded constant tuples used as an expanded call's
 * positional arguments are appended to the constant-pool tuple suffix, or
 * reuse an existing tuple constant from a later literal display. On
 * 3.10/3.11 every element also retains its separate earlier scalar slot.
 * Returns 1 for a proven folded positional tuple, 0 otherwise, -1 on a work
 * limit. */
static int folded_call_tuple(py_source *s, py_code *c, const py_expr *e,
    const py_expr *keywords, uint32_t *slot)
{
    xxbyte_python_object_desc d;
    if (!e || e->kind != PE_CONST) return 0;
    if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return 0;
    if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > PY_MAX_STACK) return 0;
    uint32_t tuple_slot;
    if (!call_constant_slot(c, e, &tuple_slot)) return 0;
    int late = py_k42_late_tuple_start(s, c);
    if (late < 0) return -1;
    bool tail = (int)tuple_slot >= late;
    bool elements = true;
    if (!tail || c->view.mode < XXBYTE_PYTHON_MODE(3, 12))
        for (uint32_t i = 0; i < d.count; ++i)
        {
            xxbyte_python_object child;
            uint32_t child_slot = 0;
            int found;
            if (xxbyte_python_object_child(s->file, e->object, i, &child) != XXBYTE_STATUS_OK) return 0;
            found = py_shape_constant_slot(s, c, child, &child_slot);
            if (found < 0) return -1;
            if (!found || child_slot >= tuple_slot) { elements = false; break; }
        }
    if (tail)
    {
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) && !elements) return 0;
    }
    else
    {
        bool any = false;
        int ordered;
        if (!elements || !keywords) return 0;
        ordered = keyword_constants_before(s, c, keywords, tuple_slot, &any, 0);
        if (ordered < 0) return -1;
        if (!ordered || !any) return 0;
    }
    *slot = tuple_slot;
    return 1;
}
/* Fold the call protocol with value identities still on the typed stack.
 * Region recovery decides whether the result is a definition or an expression. */
py_expr *py_fold_call(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t *depth, py_expr **keywords)
{
    if ((c->view.mode < XXBYTE_PYTHON_MODE(3, 10))
        && !py_release_call(s, c, p, stack, depth, keywords))
        return NULL;
    size_t argc = p->id == OP(CALL) ? p->arg : 1 + (p->raw_arg & 1);
    size_t top = *depth;
    py_expr *e, *a;
    py_expr *kw = *keywords;
    if (top < argc + 2)
        return NULL;
    py_expr *lead = stack[top - argc - 2], *callable = stack[top - argc - 1];
    if (p->id == OP(CALL_FUNCTION_EX) && (lead->kind != PE_NULL || kw))
    {
        py_reason(c->result, p, "CALL_FUNCTION_EX requires NULL and no pending KW_NAMES");
        return NULL;
    }
    e = py_new_expr(s, PE_CALL);
    if (!e)
        return NULL;
    if (lead->kind == PE_NULL)
        e->a = callable;
    else
    {
        /* 3.12 CALL's second slot is an implicit first argument.
         * Definition decoration and assert construction use it. */
        e->a = lead;
        e->flags |= 8;
        ++argc;
    }
    e->count = argc;
    e->items = py_items(s, argc);
    if (!e->items)
        return NULL;
    memcpy(e->items, stack + top - argc, argc * sizeof(*stack));
    top -= argc + (lead->kind == PE_NULL ? 2 : 1);
    if (kw)
    {
        xxbyte_python_object_desc keys;
        if (xxbyte_python_object_info(s->file, kw->object, &keys) != XXBYTE_STATUS_OK || keys.kind != XXBYTE_PYTHON_OBJECT_TUPLE
            || keys.count > p->arg)
        {
            py_reason(c->result, p, "KW_NAMES does not match the explicit argument layout");
            return NULL;
        }
        for (uint32_t i = 0; i < keys.count; i++)
        {
            xxbyte_python_object key;
            const char *name;
            if (xxbyte_python_object_child(s->file, kw->object, i, &key) != XXBYTE_STATUS_OK || (name = py_text(s, key, true)) == NULL)
                return NULL;
            for (uint32_t j = 0; j < i; j++)
            {
                xxbyte_python_object prior;
                const char *text;
                if (!s->work)
                    return NULL;
                --s->work;
                if (xxbyte_python_object_child(s->file, kw->object, j, &prior) != XXBYTE_STATUS_OK
                    || (text = py_text(s, prior, true)) == NULL || !strcmp(name, text))
                {
                    py_reason(c->result, p, "duplicate or invalid keyword name");
                    return NULL;
                }
            }
        }
        e->object = kw->object;
        kw = NULL;
    }
    if (p->id == OP(CALL_FUNCTION_EX))
    {
        xxbyte_python_object_desc tuple;
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) && argc == 2
            && e->items[0]->kind == PE_TUPLE && !e->items[0]->count)
            e->flags |= 4;
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && argc
            && e->items[0]->kind == PE_CONST
            && xxbyte_python_object_info(s->file, e->items[0]->object, &tuple) == XXBYTE_STATUS_OK
            && tuple.kind == XXBYTE_PYTHON_OBJECT_TUPLE && tuple.count)
        {
            uint32_t slot = 0;
            int folded = folded_call_tuple(s, c, e->items[0], argc == 2 ? e->items[1] : NULL, &slot);
            if (folded < 0) return NULL;
            if (folded)
            {
                py_expr *value = e->items[0], *expanded = py_new_expr(s, PE_TUPLE);
                if (!expanded || !(expanded->items = py_items(s, tuple.count))) return NULL;
                expanded->count = tuple.count;
                expanded->flags |= 2;
                expanded->object = value->object;
                expanded->identity = value->identity;
                expanded->first_op = value->first_op;
                for (uint32_t i = 0; i < tuple.count; ++i)
                {
                    xxbyte_python_object child;
                    if (xxbyte_python_object_child(s->file, value->object, i, &child) != XXBYTE_STATUS_OK
                        || !(expanded->items[i] = py_constant(s, child))) return NULL;
                }
                e->items[0] = expanded;
            }
        }
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && argc == 2 && e->items[0]->kind == PE_CONST
            && xxbyte_python_object_info(s->file, e->items[0]->object, &tuple) == XXBYTE_STATUS_OK
            && tuple.kind == XXBYTE_PYTHON_OBJECT_TUPLE && !tuple.count)
        {
            if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
            {
                uint32_t slot = 0;
                int late = py_k42_late_tuple_start(s, c);
                if (late < 0) return NULL;
                if (!call_constant_slot(c, e->items[0], &slot) || (int)slot < late)
                {
                    py_reason(c->result, p, "empty positional tuple has ambiguous constant-pool creation order");
                    return NULL;
                }
            }
            else
            {
                xxbyte_python_object last;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->view.metadata.const_count - 1, &last)
                        != XXBYTE_STATUS_OK
                    || last != e->items[0]->object)
                {
                    py_reason(c->result, p, "empty positional tuple has ambiguous constant-pool creation order");
                    return NULL;
                }
            }
            e->flags |= 4;
        }
        a = py_new_expr(s, PE_STAR);
        if (a)
            a->a = e->items[0];
        if (!a)
            return NULL;
        e->items[0] = a;
        if (argc == 2)
        {
            a = py_new_expr(s, PE_DSTAR);
            if (a)
                a->a = e->items[1];
            if (!a)
                return NULL;
            e->items[1] = a;
        }
    }
    *depth = top;
    *keywords = kw;
    return e;
}
