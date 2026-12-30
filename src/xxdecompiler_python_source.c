/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k75.h"
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_loops314.h"
#include "xxdecompiler_python_signature314.h"
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_creation.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_k84.h" /* K84 */
#include "xxdecompiler_python_legacy_defaults.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_epilogues.h"
#include "xxdecompiler_python_review_legacy.h"
#include "xxdecompiler_python_legacy_exits56.h"
#include "xxdecompiler_python_legacy_provenance.h"
#include <stdio.h>
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_k87.h" /* K87 */
#include <string.h>
/* A leading NOP folded from a constant loop/branch can be spelled as a
 * single pass only when the body has no return/yield continuation: every
 * reachable exit already raises, so no shared implicit-return copy can
 * distinguish the folded construct from the pass spelling. */
static bool leading_raise_exit(const py_code *c, uint32_t first)
{
    bool raises = false;
    if (!c || first >= c->norm.count || c->norm.generator) return false;
    for (uint32_t i = first; i < c->norm.count; ++i)
    {
        const py_op *p = c->norm.ops + i;
        if (p->id == XXBYTE_PYTHON_ID_RETURN_VALUE || p->id == XXBYTE_PYTHON_ID_RETURN_CONST
            || p->id == XXBYTE_PYTHON_ID_YIELD_VALUE || p->id == XXBYTE_PYTHON_ID_YIELD_FROM
            || p->id == XXBYTE_PYTHON_ID_RERAISE || (p->flags & PY_SETUP)) return false;
        if (p->id == XXBYTE_PYTHON_ID_RAISE_VARARGS) raises = true;
    }
    return raises;
}
/* A run of leading NOPs before straight-line code is the compiler's
 * spelling of one or more pass statements (or folded constant tests whose
 * suites are empty). Emitting them as pass keeps the exact bytecode when the
 * folded block left no unused names, constants or locals. The same shape
 * occurs when -OO strips a function docstring before a branch. */
static bool leading_pass_nops(py_source *s, const py_code *c, uint32_t first)
{
    if (!s || !c || first >= c->norm.count
        || c->norm.ops[first].id != XXBYTE_PYTHON_ID_NOP) return false;
    uint32_t end = first;
    while (end < c->norm.count && c->norm.ops[end].id == XXBYTE_PYTHON_ID_NOP)
    {
        if (!s->work) return false;
        --s->work;
        ++end;
    }
    if (end >= c->norm.count) return false;
    if (c->view.metadata.name_count)
    {
        if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 12)
            || !(c->view.metadata.flags & 1u)) return false;
        for (uint32_t slot = 0; slot < c->view.metadata.name_count; ++slot)
        {
            bool used = false;
            for (uint32_t i = end; i < c->norm.count && !used; ++i)
            {
                if (!s->work) return false;
                --s->work;
                const py_op *p = c->norm.ops + i;
                used = p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_INDEX
                    && p->raw.operands[0].kind == XXBYTE_INDEX_NAME && p->arg == slot;
            }
            if (!used) return false;
        }
    }
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if ((p->flags & PY_JUMP) && p->target >= first && p->target < end) return false;
    }
    for (uint32_t slot = 1; slot < c->view.metadata.const_count; ++slot)
    {
        bool used = false;
        for (uint32_t i = end; i < c->norm.count && !used; ++i)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *p = c->norm.ops + i;
            if ((p->id == XXBYTE_PYTHON_ID_LOAD_CONST || p->id == XXBYTE_PYTHON_ID_KW_NAMES)
                && p->arg == slot) used = true;
        }
        if (!used) return false;
    }
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) ? 1u : 0u) + ((c->view.metadata.flags & 8u) ? 1u : 0u);
    for (uint32_t local = parameters; local < c->view.metadata.fast_count; ++local)
    {
        bool used = false;
        for (uint32_t i = end; i < c->norm.count && !used; ++i)
        {
            if (!s->work) return false;
            --s->work;
            const py_op *p = c->norm.ops + i;
            if (p->arg != local) continue;
            if (p->id == XXBYTE_PYTHON_ID_LOAD_FAST || p->id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK
                || p->id == XXBYTE_PYTHON_ID_STORE_FAST || p->id == XXBYTE_PYTHON_ID_DELETE_FAST
                || p->id == XXBYTE_PYTHON_ID_LOAD_DEREF || p->id == XXBYTE_PYTHON_ID_STORE_DEREF
                || p->id == XXBYTE_PYTHON_ID_DELETE_DEREF || p->id == XXBYTE_PYTHON_ID_LOAD_CLOSURE
                || p->id == XXBYTE_PYTHON_ID_MAKE_CELL || p->id == XXBYTE_PYTHON_ID_LOAD_CLASSDEREF) used = true;
        }
        if (!used) return false;
    }
    return true;
}
static bool local_layout(py_source *s, py_code *c)
{
    bool modern = c->view.mode >= XXBYTE_PYTHON_MODE(3, 11);
    size_t count = modern ? c->view.metadata.fast_count : (size_t)c->view.metadata.local_count
        + c->view.metadata.cell_count + c->view.metadata.free_count;
    uint8_t *kinds = (uint8_t *)xdc_arena_alloc(&s->arena, count ? count : 1);
    c->locals = (xxbyte_python_object *)xdc_arena_alloc(&s->arena, (count ? count : 1) * sizeof(*c->locals));
    if (!kinds || !c->locals || count > UINT32_MAX)
        return false;
    c->kinds = kinds;
    if (modern)
    {
        const uint8_t *raw;
        if (xxbyte_python_string_bytes(s->file, c->view.members[XXBYTE_PYTHON_CODE_LOCALSPLUS_KINDS], 0, count, &raw) != XXBYTE_STATUS_OK)
            return false;
        memcpy(kinds, raw, count);
    }
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t slot = i;
        xxbyte_python_code_field field = XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES;
        if (!modern)
        {
            if (slot < c->view.metadata.local_count)
                field = XXBYTE_PYTHON_CODE_VARNAMES, kinds[i] = 32;
            else if ((slot -= c->view.metadata.local_count) < c->view.metadata.cell_count)
                field = XXBYTE_PYTHON_CODE_CELLVARS, kinds[i] = 64;
            else
                slot -= c->view.metadata.cell_count, field = XXBYTE_PYTHON_CODE_FREEVARS, kinds[i] = 128;
        }
        if (xxbyte_python_object_child(s->file, c->view.members[field], slot, c->locals + i) != XXBYTE_STATUS_OK)
            return false;
    }
    c->view.metadata.fast_count = (uint32_t)count;
    if (modern)
        c->qualname = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_QUALNAME], false);
    return true;
}
/* Publish per-code outcomes from the printed tree. A code object is
 * structured only when it and every enclosing body are printed as source; a
 * detached definition is its own publication root, so its subtree is judged
 * from the detached node, not from the fallback that encloses it. */
static void py_publish_outcomes(py_source *s, xxdecompiler_unit_result *result)
{
    if (s->annotation_protocol_invalid)
        for (size_t i = 0; i < s->count; i++)
        {
            s->codes[i].published = 0;
            py_reason(s->codes[i].result, NULL, "3.14 annotation protocol has no faithful enclosing source context");
        }
    for (size_t i = 0; i < s->count; i++)
    {
        if (!s->codes[i].detached && !s->codes[i].annotation_owner)
        {
            size_t parent = s->codes[i].parent;
            for (unsigned depth = 0; parent < s->count && depth < 65; depth++)
            {
                if (s->codes[parent].detached && s->codes[parent].published == 2)
                    break;
                if (!s->print_work || s->codes[parent].published != 2)
                {
                    s->codes[i].published = 0;
                    break;
                }
                --s->print_work;
                parent = s->codes[parent].parent;
            }
        }
    }
    for (size_t i = 0; i < s->count; i++)
    {
        size_t owner = s->codes[i].annotation_owner;
        if (owner && owner <= s->count && s->codes[i].state == 2)
            s->codes[i].published = ((s->codes[owner - 1].published == 2 && !s->codes[owner - 1].detached)
                || py314_signature_published(s, s->codes + i) || py314_annotation_published(s, s->codes + i)) ? 2 : 0;
    }
    for (size_t i = 0; i < s->count; i++)
    {
        xxdecompiler_unit_code_result *entry = result->code_objects + i;
        if (s->codes[i].published == 2)
        {
            entry->outcome = XXDECOMPILER_CODE_STRUCTURED;
            entry->reason[0] = 0;
            entry->opcode[0] = 0;
            entry->offset = 0;
            ++result->structured_count;
        }
        else if (entry->outcome == XXDECOMPILER_CODE_FAILED)
            ++result->failed_count;
        else
        {
            entry->outcome = XXDECOMPILER_CODE_FALLBACK;
            py_reason(entry, NULL, "enclosing body fallback; creation site unknown");
            ++result->fallback_count;
        }
    }
    result->complete = result->structured_count == s->count;
}
/* Analyze every code object before region recovery, including descendants of
 * a fallback. Independent scratch arenas keep flow memory per object. Returns
 * false when a malformed descendant must not enter the pipeline; the unit
 * path retains its exact validation diagnostics and failed outcomes. */
static bool py_prepared_region_block(const py_code *c, uint32_t first)
{
    for (const py_try_region *r = c->tries; r; r = r->next)
        if (first >= r->dispatch && first < r->after) return true;
    return false;
}
/* Modern compilers still emit an out-of-line handler when a try suite cannot
 * raise (a return/break body, or a dead finally protection). The handler is
 * recovered only after the flow proof, so admit its unreachable range here;
 * exception preparation and cleanup recovery still prove its exact shape. */
static bool py_modern_dead_handler_block(const py_code *c, const py_cfg *g, uint32_t first)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return false;
    for (uint32_t pc = 2; pc + 1 < c->norm.count; pc++)
    {
        if (ops[pc].id != XXBYTE_PYTHON_ID_PUSH_EXC_INFO || first < pc) continue;
        if (g->flow_reachable[g->block_at[pc]]) continue;
        bool live = false;
        for (size_t i = 0; i < g->exception_count; i++)
        {
            const py_exception *e = g->exceptions + i;
            if (e->target != pc || e->lasti || e->first >= c->norm.count) continue;
            size_t block = g->block_at[e->first];
            if (block < g->normal.count && g->flow_reachable[block]) { live = true; break; }
        }
        if (live) continue;
        for (size_t i = 0; i < g->exception_count; i++)
        {
            const py_exception *e = g->exceptions + i;
            if (!e->lasti || !e->depth || !(e->first <= pc && pc < e->end)) continue;
            uint32_t t = e->target;
            if (t + 3 > c->norm.count || ops[t].id != XXBYTE_PYTHON_ID_COPY || ops[t].arg != 3
                || ops[t + 1].id != XXBYTE_PYTHON_ID_POP_EXCEPT || ops[t + 2].id != XXBYTE_PYTHON_ID_RERAISE
                || ops[t + 2].arg != 1) continue;
            if (first <= t) return true;
        }
    }
    return false;
}
static bool py_analyze_codes(py_source *s)
{
    /* Repeated table-order and detached-sibling proofs read the same
       immutable marshal strings. Retain one copy per handle. */
    if (s->count > 64)
    {
        s->text_count = xxbyte_python_object_count(s->file);
        if (s->text_count > SIZE_MAX / sizeof(*s->text_cache)
            || !(s->text_cache = (const char **)xdc_arena_alloc(&s->arena, s->text_count * sizeof(*s->text_cache)))) return false;
        memset(s->text_cache, 0, s->text_count * sizeof(*s->text_cache));
    }
    for (size_t i = 0; i < s->count; i++)
    {
        py_code *c = s->codes + i;
        py_cfg graph;
        xxbyte_python_code_view graph_view;
        xdc_arena scratch;
        c->parent = SIZE_MAX;
        c->region_exit = PY_NO_INDEX;
        c->result = s->result->code_objects + i;
        if (xxbyte_python_object_code_view(s->file, xdc_python_method_object(s->context, i), &c->view) != XXBYTE_STATUS_OK
            || xdc_python_validate(s->file, c->view.object, c->result) != XXDECOMPILER_OK)
            return false;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
        {
            c->release314 = (py314_state *)xdc_arena_alloc(&s->arena, sizeof(py314_state));
            if (!c->release314) { py_reason(c->result, NULL, "3.14 recovery state allocation limit"); continue; }
            memset(c->release314, 0, sizeof(py314_state));
        }
        if (!local_layout(s, c) || !py_types_init(s, c) || !py_normalize(&c->view, &s->arena, &s->work, &c->norm, c->result))
        {
            continue;
        }
        if (!py_gen_prepare(s, c, &graph_view)) continue;
        if (!py_legacy_literal_history(s, c)) continue;
        if (!py_legacy_cleanup_plan(s, c)) continue;
        if (!py_fold36_prepare(s, c)) continue;
        if (!py_legacy_default_peaks(s, c)) continue;
        if (!py314_fast_paths(s, c)) continue;
        if (!py_exception_preflight(&c->norm, c->result)) continue;
        /* K42: identical terminal exit copies, redirected only when revalidated. */
        if (!py_clone_exits(s, c, &graph_view)) { py_reason(c->result, NULL, "source node/allocation/work limit"); continue; }
        xdc_arena_init(&scratch, 64u * 1024u * 1024u);
        bool ok = py_graphs(&graph_view, &c->norm, &scratch, &graph, c->result);
        if (ok)
            ok = py_dataflow(&c->view, &c->norm, &graph, &scratch, c->result) || py_k84_compiler_stacksize(s, c, &graph); /* K84 */
        /* I14: a 3.6 constant-fold history raises the compiler's stack depth at
         * the folded expression; the raw handler replays prove co_stacksize
         * without it, so protected code the literal-aware replay models must
         * pass it (outside its model the earlier proofs stand). */
        if (ok && graph.exception_count && py_fold36_active(s, c) && py_legacy_literal_handler_modelled(&c->view, &c->norm)
            && !py_legacy_literal_handler_stacksize(&c->view, &c->norm, &scratch))
        {
            py_reason(c->result, NULL, "3.6 fold history in protected code has no literal-aware stack proof");
            ok = false;
        }
        if (ok && graph.exception_count)
            ok = py_handler_graphs(&c->norm, &graph, c->result);
        if (ok) ok = py_legacy_dead_blocks(s, c, &graph);
        if (ok) ok = py_legacy_handler_dead_tail(s, c, &graph);
        if (ok) ok = py_legacy_dead_handler_epilogues(s, c, &graph);
        if (ok) ok = py_legacy_protected_dead(s, c, &graph);
        if (ok) ok = py_legacy_bare_epilogues(s, c, &graph);
        if (ok) ok = py_legacy_exits56_dead(s, c, &graph);
        if (ok && !(ok = py_legacy_provenance_dead(s, c, &graph))) py_reason(c->result, NULL, "source node/allocation/work limit"); /* K63 */
        if (ok) ok = py_legacy_history_preflight(s, c);
        if (ok)
            for (size_t j = 0; j < graph.normal.count; j++)
                if (!graph.flow_reachable[j] && !(c->norm.ops[graph.blocks[j].first].flags & PY_LEGACY_DEAD)
                    && !py_k87_dead_source(c, graph.blocks[j].first) /* K87 */
                    && !py_gen_unreachable(&c->norm, graph.blocks[j].first, graph.blocks[j].end)
                    && !py_star_orphan(c, graph.blocks[j].first, graph.blocks[j].end)
                    && !py_prepared_region_block(c, graph.blocks[j].first)
                    && !py_modern_dead_handler_block(c, &graph, graph.blocks[j].first)
                    && !(graph.blocks[j].first == 2 && graph.blocks[j].end == 4 && py_legacy_folded_true_return(s, c, 1))
                    && !(graph.blocks[j].end == graph.blocks[j].first + 1 && graph.blocks[j].first >= 2
                        && py_legacy_folded_true_stmt(s, c, graph.blocks[j].first - 2, NULL))
                    && !py_legacy_finally_exit_epilogue(s, c, &graph, graph.blocks[j].first, graph.blocks[j].end))
                {
                    py_reason(c->result, c->norm.ops + graph.blocks[j].first,
                        "unreachable compiler block requires scope/exit provenance");
                    ok = false;
                    break;
                }
        if (ok)
        {
            bool loop = false, branch = false;
            size_t first = 0;
            for (size_t j = 0; j < graph.normal.count; j++)
                loop |= graph.normal.loops[j * graph.normal.count + j] != 0;
            for (size_t j = 0; j < c->norm.count; j++)
                branch |= (c->norm.ops[j].flags & PY_COND) && !(j + 1 < c->norm.count
                    && c->norm.ops[j + 1].id == XXBYTE_PYTHON_ID_LOAD_ASSERTION_ERROR);
            while (first < c->norm.count && ((c->norm.ops[first].flags & PY_GEN_SKIP) || c->norm.ops[first].id == XXBYTE_PYTHON_ID_RESUME
                    || c->norm.ops[first].id == XXBYTE_PYTHON_ID_MAKE_CELL || c->norm.ops[first].id == XXBYTE_PYTHON_ID_COPY_FREE_VARS))
                ++first;
            if (!graph.exception_count && !loop && branch && first < c->norm.count && c->norm.ops[first].id == XXBYTE_PYTHON_ID_NOP
                && !py_k75_leading_loop(s, c, (uint32_t)first) && !leading_raise_exit(c, (uint32_t)first)
                && !py_leading_true_if(s, c, (uint32_t)first) && !leading_pass_nops(s, c, (uint32_t)first)) /* K75 */
            {
                py_reason(c->result, c->norm.ops + first, "folded leading block has no loop/exit provenance");
                ok = false;
            }
        }
        if (ok && graph.exception_count)
        {
            c->exceptions = (py_exception *)xdc_arena_alloc(&s->arena, graph.exception_count * sizeof(py_exception));
            if (!c->exceptions) ok = false;
            else
            {
                c->exception_count = graph.exception_count;
                memcpy(c->exceptions, graph.exceptions, graph.exception_count * sizeof(py_exception));
            }
        }
        if (ok && graph.normal.reducible)
        {
            size_t blocks = graph.normal.count;
            c->block_count = blocks;
            c->block_at = (uint32_t *)xdc_arena_alloc(&s->arena, (c->norm.count + 1) * sizeof(uint32_t));
            c->block_first = (uint32_t *)xdc_arena_alloc(&s->arena, blocks * sizeof(uint32_t));
            c->input_depths = (int32_t *)xdc_arena_alloc(&s->arena, blocks * sizeof(int32_t));
            c->loops = (uint8_t *)xdc_arena_alloc(&s->arena, blocks * blocks);
            c->dominators = (uint8_t *)xdc_arena_alloc(&s->arena, blocks * blocks);
            c->postdominators = (uint8_t *)xdc_arena_alloc(&s->arena, blocks * blocks);
            if (!c->block_at || !c->block_first || !c->input_depths || !c->loops || !c->dominators || !c->postdominators)
                py_reason(c->result, NULL, "retained region graph allocation limit");
            else
            {
                memcpy(c->block_at, graph.block_at, (c->norm.count + 1) * sizeof(uint32_t));
                memcpy(c->input_depths, graph.input_depths, blocks * sizeof(int32_t));
                memcpy(c->loops, graph.normal.loops, blocks * blocks);
                memcpy(c->dominators, graph.normal.dom, blocks * blocks);
                memcpy(c->postdominators, graph.normal.postdom, blocks * blocks);
                for (size_t j = 0; j < blocks; j++) c->block_first[j] = graph.blocks[j].first;
                /* I11: 3.6-3.9 never keep an unused True for a constant loop;
                 * the exemption below is for 3.10/3.11 only. */
                for (size_t j = 0; c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && j < c->norm.count; j++)
                    if (c->norm.ops[j].id == XXBYTE_PYTHON_ID_NOP
                        && (c->loops[(size_t)c->block_at[j] * blocks + c->block_at[j]]
                            || (j + 1 < c->norm.count && c->loops[(size_t)c->block_at[j + 1] * blocks + c->block_at[j + 1]])))
                        c->constant_loop = true;
            }
        }
        else if (ok)
            py_reason(c->result, NULL, "irreducible normal-flow graph");
        xdc_graph_free(&graph.normal);
        xdc_arena_free(&scratch);
        (void)ok;
    }
    return true;
}
bool py_source_module(const void *context, const xxdecompiler_unit_options *options, xxdecompiler_unit_result *result, xdc_writer *output)
{
    const xxdecompiler_method *py27_method = xdc_python_method(context, 0);
    if (py27_method && py27_method->mode == XXBYTE_PYTHON_MODE(2, 7)) return py27_source_module(context, options, result, output);
    py_source s = { 0 };
    bool complete, produced = false;
    xdc_writer candidate;
    size_t failed = SIZE_MAX;
    s.context = context;
    s.file = xdc_python_reader(context);
    s.count = result->code_object_count;
    s.result = result;
    s.options = options;
    s.work = py_module_work(options, s.count);
    s.print_work = s.work;
    xdc_arena_init(&s.arena, 128u * 1024u * 1024u);
    if (!s.count || s.count > 100000)
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    s.codes = (py_code *)xdc_arena_alloc(&s.arena, s.count * sizeof(*s.codes));
    if (!s.codes)
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    memset(s.codes, 0, s.count * sizeof(*s.codes));
    if (!py_analyze_codes(&s))
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    /* Recover the code-object tree from the marshal constants so a child can
     * be placed even when its enclosing body never recovers. */
    if (!py_detached_parents(&s) || !py_shape_qualnames(&s))
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    /* K27: damaged-input facts refuse a code object before any recovery path
     * (definitions, comprehensions, generator expressions) can claim it. */
    for (size_t i = 0; i < s.count; i++)
        if (!s.codes[i].result->reason[0])
            s.codes[i].damaged_refused = !py_damaged_code(&s, s.codes + i);
    if (!py314_interfaces(&s) || !py_review_legacy_interfaces(&s)) { xdc_arena_free(&s.arena); return false; }
    /* Recover independent bodies as well, so the reason names the actual
     * construct rather than only saying that its enclosing scope failed, and
     * so a structured child of a fallback body can be detached. Class bodies
     * carry no CO_OPTIMIZED flag; functions do. */
    complete = py_recover(&s, s.root, false, 0);
    for (size_t i = 0; i < s.count; i++)
    {
        py_code *c = s.codes + i;
        if (i == s.root || c->state == 2 || c->result->reason[0])
            continue;
        (void)py_recover(&s, i, !(c->view.metadata.flags & 1u), 0);
    }
    /* Withhold unproven legacy histories first: detached preparation must see
     * the final recovery state of every body. */
    py_legacy_publication(&s, false);
    if (!py_creation_prepare(&s)) { xdc_arena_free(&s.arena); return false; }
    xdc_writer_init(&candidate, output->text.limit);
    s.printed_count = (size_t)s.next_value + 1;
    s.printed = (uint8_t *)xdc_arena_alloc(&s.arena, s.printed_count);
    if (s.printed)
    {
        memset(s.printed, 0, s.printed_count);
        s.print_used = 0;
    }
    else
        complete = false;
    if (complete)
        complete = py_print_code(&s, &candidate, s.root, 0);
    /* A recovered non-root body that declined only while printing owned its
     * implicit children when detached preparation ran. Prepare them now and
     * print the module once more; the declined body stays a named fallback. */
    if (complete && candidate.text.status == XXDECOMPILER_OK && candidate.text.size && py_creation_declined(&s))
    {
        candidate.text.size = 0;
        candidate.text.data[0] = 0;
        candidate.indent = 0;
        candidate.start = true;
        if (s.printed) memset(s.printed, 0, s.printed_count);
        s.print_used = 0;
        s.counted_bytes = s.counted_lines = 0;
        s.line_writer = NULL;
        for (size_t i = 0; i < s.count; i++)
        {
            s.codes[i].published = 0;
            s.codes[i].detached = 0;
        }
        if (!py_creation_prepare(&s)) { xdc_writer_free(&candidate); xdc_arena_free(&s.arena); return false; }
        complete = py_print_code(&s, &candidate, s.root, 0);
    }
    if (complete && candidate.text.status == XXDECOMPILER_OK && candidate.text.size)
    {
        produced = true;
        py_publish_outcomes(&s, result);
        if (!result->complete)
        {
            xdc_writer_comment(output, "INCOMPLETE Python module; marked fallback bodies are not recovered source");
            xdc_writer_write(output, candidate.text.data);
        }
        else
        {
        xdc_writer_free(output);
        *output = candidate;
        memset(&candidate, 0, sizeof(candidate));
        }
    }
    else
    {
        /* Discard any partial root print and stale publication state before
         * attempting a detached module. */
        if (candidate.text.status == XXDECOMPILER_OK)
        {
            candidate.text.size = 0;
            if (candidate.text.data)
                candidate.text.data[0] = 0;
            candidate.indent = 0;
            candidate.start = true;
            if (s.printed) memset(s.printed, 0, s.printed_count);
            s.print_used = 0;
            s.counted_bytes = s.counted_lines = 0;
            s.line_writer = NULL;
            for (size_t i = 0; i < s.count; i++)
            {
                s.codes[i].published = 0;
                s.codes[i].detached = 0;
            }
        }
        if (candidate.text.status == XXDECOMPILER_OK) py_legacy_publication(&s, true);
        /* Children that the recovered root owned when detached preparation
         * ran are prepared now that the root will stay an opaque fallback. */
        bool prepared = true;
        if (s.codes[s.root].state == 2 && !s.creation_retry)
        {
            s.creation_retry = true;
            prepared = py_creation_prepare(&s);
        }
        if (prepared && candidate.text.status == XXDECOMPILER_OK && py_print_detached_module(&s, &candidate))
        {
            produced = true;
            /* The module body fell back, but at least one child is structured
             * on its own and is printed detached. The module stays a fallback. */
            py_publish_outcomes(&s, result);
            xdc_writer_comment(output, "INCOMPLETE Python module; marked fallback bodies are not recovered source");
            xdc_writer_write(output, candidate.text.data);
        }
        else
        {
        complete = false;
        for (size_t i = 0; i < s.count; i++)
            if (result->code_objects[i].reason[0])
            {
                failed = i;
                break;
            }
        if (failed == SIZE_MAX)
        {
            failed = 0;
            py_reason(result->code_objects, NULL,
                candidate.text.status == XXDECOMPILER_OK ? "source constant/expression/signature is not faithfully representable"
                                                         : "source printer output/work limit");
        }
        for (size_t i = 0; i < s.count; i++)
            if (!result->code_objects[i].reason[0])
                snprintf(result->code_objects[i].reason, sizeof(result->code_objects[i].reason),
                    "module recovery refused by code object %zu; creation site retained inside fallback", failed);
        }
    }
    xdc_writer_free(&candidate);
    xdc_arena_free(&s.arena);
    return produced;
}
static bool py_is_descendant(const py_source *s, size_t index, size_t ancestor)
{
    for (unsigned depth = 0; index < s->count && depth < 65; depth++)
    {
        if (index == ancestor)
            return true;
        index = s->codes[index].parent;
    }
    return false;
}
/* Decompile one code object as structured source (console --decompile #N).
 * Printed parents supply creation facts; opaque parents use detached rules.
 * The module (index 0) is printed as the whole unit. An unsupported body is
 * printed as a marked fallback. Returns true when source was produced. */
bool py_source_code(const void *context, const xxdecompiler_unit_options *options, size_t code_index, xxdecompiler_unit_result *result,
    xdc_writer *output)
{
    const xxdecompiler_method *py27_method = xdc_python_method(context, 0);
    if (py27_method && py27_method->mode == XXBYTE_PYTHON_MODE(2, 7)) return py27_source_selection(context, options, code_index, result, output);
    py_source s = { 0 };
    xdc_writer candidate;
    bool structured = false;
    s.context = context;
    s.file = xdc_python_reader(context);
    s.count = result->code_object_count;
    s.result = result;
    s.options = options;
    s.work = options && options->max_instructions ? options->max_instructions : 8u * 1024u * 1024u;
    s.print_work = s.work;
    xdc_arena_init(&s.arena, 128u * 1024u * 1024u);
    if (!s.count || s.count > 100000 || code_index >= s.count)
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    s.codes = (py_code *)xdc_arena_alloc(&s.arena, s.count * sizeof(*s.codes));
    if (!s.codes)
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    memset(s.codes, 0, s.count * sizeof(*s.codes));
    if (!py_analyze_codes(&s))
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    if (!py_detached_parents(&s) || !py_shape_qualnames(&s))
    {
        xdc_arena_free(&s.arena);
        return false;
    }
    /* K27: damaged-input facts refuse a code object before any recovery path
     * (definitions, comprehensions, generator expressions) can claim it. */
    for (size_t i = 0; i < s.count; i++)
        if (!s.codes[i].result->reason[0])
            s.codes[i].damaged_refused = !py_damaged_code(&s, s.codes + i);
    if (!py314_interfaces(&s) || !py_review_legacy_interfaces(&s)) { xdc_arena_free(&s.arena); return false; }
    /* Recover parents as well: creation facts belong to the enclosing body.
     * The selection printer proves which recovered sites actually publish. */
    (void)py_recover(&s, s.root, false, 0);
    for (size_t i = 0; i < s.count; i++)
    {
        if (i == s.root || s.codes[i].state == 2 || s.codes[i].result->reason[0])
            continue;
        (void)py_recover(&s, i, !(s.codes[i].view.metadata.flags & 1u), 0);
    }
    if (!py_creation_prepare(&s)) { xdc_arena_free(&s.arena); return false; }
    xdc_writer_init(&candidate, output->text.limit);
    s.printed_count = (size_t)s.next_value + 1;
    s.printed = (uint8_t *)xdc_arena_alloc(&s.arena, s.printed_count);
    if (!s.printed)
    {
        xdc_writer_free(&candidate);
        xdc_arena_free(&s.arena);
        return false;
    }
    memset(s.printed, 0, s.printed_count);
    s.print_used = 0;
    bool produced = false;
    if (code_index == s.root)
    {
        structured = py_print_code(&s, &candidate, s.root, 0);
        if (!structured)
        {
            candidate.text.size = 0;
            if (candidate.text.data)
                candidate.text.data[0] = 0;
            candidate.indent = 0;
            candidate.start = true;
            candidate.text.status = XXDECOMPILER_OK;
            for (size_t i = 0; i < s.count; i++)
            {
                s.codes[i].published = 0;
                s.codes[i].detached = 0;
            }
            bool prepared = true;
            if (s.codes[s.root].state == 2 && !s.creation_retry)
            {
                s.creation_retry = true;
                prepared = py_creation_prepare(&s);
            }
            if (prepared) (void)py_print_detached_module(&s, &candidate);
        }
        produced = candidate.text.status == XXDECOMPILER_OK && candidate.text.size != 0;
        structured = s.codes[s.root].published == 2;
    }
    else
    {
        bool known = false;
        produced = py_print_selection(&s, &candidate, code_index, &known);
        structured = produced && s.codes[code_index].published == 2;
        if (!produced && !known && candidate.text.status == XXDECOMPILER_OK
            && py_detached_alone(&s, code_index) && py_detached_prelude(&s, &candidate, code_index))
        {
            /* The detached selection is a new lexical publication root.
             * Recovered but omitted ancestors must not unmangle attributes
             * or introduce declarations into this standalone definition. */
            size_t previous_parent = s.codes[code_index].parent;
            s.codes[code_index].parent = SIZE_MAX;
            structured = py_print_detached(&s, &candidate, code_index, 0);
            s.codes[code_index].parent = previous_parent;
        }
        if (produced || structured)
            produced = true;
        else
        {
            candidate.text.size = 0;
            if (candidate.text.data)
                candidate.text.data[0] = 0;
            candidate.indent = 0;
            candidate.start = true;
            candidate.text.status = XXDECOMPILER_OK;
            for (size_t i = 0; i < s.count; i++)
            {
                s.codes[i].published = 0;
                s.codes[i].detached = 0;
            }
            produced = py_print_code_fallback(&s, &candidate, code_index);
        }
    }
    /* Enclosing definitions may be retained as lexical context, but only the
     * selected subtree receives structured credit. */
    for (size_t i = 0; i < s.count; i++)
        if (i != code_index && !py_is_descendant(&s, i, code_index))
        {
            s.codes[i].published = s.codes[i].detached = 0;
            py_reason(s.codes[i].result, NULL, "unselected code object; retained context has no selection credit");
        }
    if (!produced || candidate.text.status != XXDECOMPILER_OK || !candidate.text.size)
    {
        xdc_writer_free(&candidate);
        xdc_arena_free(&s.arena);
        return false;
    }
    py_publish_outcomes(&s, result);
    xdc_writer_write(output, candidate.text.data);
    xdc_writer_free(&candidate);
    xdc_arena_free(&s.arena);
    return output->text.status == XXDECOMPILER_OK;
}
