/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* CPython 3.14 context-manager protocol.
 *
 * 3.14 removed BEFORE_WITH and BEFORE_ASYNC_WITH. The compiler emits
 *
 *     COPY 1; LOAD_SPECIAL __exit__; SWAP 2; SWAP 3; LOAD_SPECIAL __enter__; CALL 0
 *
 * (__aexit__/__aenter__ for async with), which leaves the bound exit method,
 * its self (the manager) and the enter result: one stack slot more than
 * BEFORE_WITH. The exit call passes three None arguments with CALL 3, a
 * value returned from the body is moved below exit and self with SWAP 3;
 * SWAP 2, and the suppression path pops one slot more.
 *
 * The normalizer folds the exact six-operation acquisition into one canonical
 * BEFORE_WITH/BEFORE_ASYNC_WITH whose raw instruction stays the final CALL 0.
 * Interior offsets stop being boundaries, so a jump or exception-table edge
 * into the sequence is refused, and any LOAD_SPECIAL outside the sequence is
 * refused. The cleanup recognizer then proves the rest of the protocol with
 * the release-specific counts below. */
#include "xxdecompiler_python_releases.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

static bool adjacent(const py_op *a, const py_op *b)
{
    return !(a->flags & PY_RELEASE_SPLIT) && !(b->flags & PY_RELEASE_SPLIT) && b->offset == a->offset + a->raw.size;
}

bool py314_with_fused(const py_op *p)
{
    return p && p->raw.mode == PY(14) && p->raw.id == OP(CALL) && (p->id == OP(BEFORE_WITH) || p->id == OP(BEFORE_ASYNC_WITH));
}

bool py314_fold_with(const xxbyte_python_code_view *v, py_norm *n, xdc_arena *a, xxdecompiler_unit_code_result *r)
{
    if (v->mode != PY(14)) return true;
    size_t old = n->count;
    bool any = false;
    for (size_t i = 0; i < old; i++) any |= n->ops[i].id == OP(LOAD_SPECIAL);
    if (!any) return true;
    uint32_t *map = (uint32_t *)xdc_arena_alloc(a, (old + 1) * sizeof(uint32_t));
    if (!map)
    {
        py_reason(r, NULL, "3.14 context manager normalization allocation limit");
        return false;
    }
    size_t w = 0;
    for (size_t i = 0; i < old;)
    {
        const py_op *p = n->ops + i;
        if (p->id == OP(COPY) && p->arg == 1 && i + 5 < old)
        {
            const py_op *x = p + 1, *s2 = p + 2, *s3 = p + 3, *e = p + 4, *call = p + 5;
            bool async = x->raw_arg == 3;
            if (x->id == OP(LOAD_SPECIAL) && (x->raw_arg == 1 || x->raw_arg == 3)
                && s2->id == OP(SWAP) && s2->arg == 2 && s3->id == OP(SWAP) && s3->arg == 3
                && e->id == OP(LOAD_SPECIAL) && e->raw_arg == (async ? 2u : 0u)
                && call->id == OP(CALL) && call->raw.id == OP(CALL) && call->raw_arg == 0 && !(call->flags & (PY_JUMP | PY_COND))
                && adjacent(p, x) && adjacent(x, s2) && adjacent(s2, s3) && adjacent(s3, e) && adjacent(e, call))
            {
                py_op fused = *call;
                fused.id = async ? OP(BEFORE_ASYNC_WITH) : OP(BEFORE_WITH);
                fused.arg = 0;
                fused.offset = p->offset;
                fused.raw.mnemonic = "LOAD_SPECIAL";
                map[i] = (uint32_t)w;
                for (size_t k = 1; k < 6; k++) map[i + k] = PY_NO_INDEX;
                n->ops[w++] = fused;
                i += 6;
                continue;
            }
        }
        if (p->id == OP(LOAD_SPECIAL))
        {
            py_reason(r, p, "3.14 special method acquisition requires context manager protocol");
            return false;
        }
        map[i] = (uint32_t)w;
        if (w != i) n->ops[w] = *p;
        ++w;
        ++i;
    }
    map[old] = (uint32_t)w;
    n->count = w;
    for (size_t u = 0; u < n->units; u++)
        if (n->offsets[u] != PY_NO_INDEX)
            n->offsets[u] = n->offsets[u] <= old ? map[n->offsets[u]] : PY_NO_INDEX;
    return true;
}

bool py314_with_effect(const py_op *p, xxbyte_python_stack_info *info)
{
    if (!py314_with_fused(p)) return false;
    memset(info, 0, sizeof(*info));
    info->minimum_depth = 1;
    info->net = 2;
    return true;
}

uint32_t py314_with_exit_arg(const py_code *c)
{
    return c->view.mode == PY(14) ? 3u : 2u;
}

unsigned py314_with_swaps(const py_code *c, uint32_t pc, uint32_t limit)
{
    const py_op *ops = c->norm.ops;
    if (limit > c->norm.count) limit = (uint32_t)c->norm.count;
    if (c->view.mode != PY(14)) return pc < limit && ops[pc].id == OP(SWAP) && ops[pc].arg == 2 ? 1u : 0u;
    return pc + 1 < limit && ops[pc].id == OP(SWAP) && ops[pc].arg == 3 && ops[pc + 1].id == OP(SWAP) && ops[pc + 1].arg == 2 ? 2u : 0u;
}

unsigned py314_with_pops(const py_code *c)
{
    return c->view.mode == PY(14) ? 5u : 4u;
}
