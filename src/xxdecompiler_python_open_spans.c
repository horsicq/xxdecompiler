/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_open_spans.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_k58.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Bounds. A code object is offered at most SPAN_CAP view recoveries; a span
 * holds at most SPAN_OPS instructions. Larger inputs keep the ordinary path. */
#define SPAN_CAP 4096u
#define SPAN_OPS 65536u
#define SPAN_DEPTH 48u
#define SPAN_ENTRIES 1024u
/* A declined probe restores every code object it may have created: at most
 * SPAN_CHILDREN code objects (children with all their descendants) per span. */
#define SPAN_CHILDREN 256u
enum { SPAN_UNKNOWN = 0, SPAN_VIEW = 1, SPAN_DECLINED = 2 };
typedef struct span_code
{
    uint8_t *open;        /* 1: the instruction may belong to an open span */
    uint8_t *entered;     /* 1: target of a jump that only a handler reaches */
    uint8_t *component;   /* ordinary entry or a distinct admitted handler root */
    uint32_t *suite;      /* 0 outside every protected suite, else 1 + the innermost suite's handler */
    uint8_t *decision;    /* SPAN_* per span start */
    uint8_t *zone;        /* 1: inside statements the ordinary recovery proved */
    uint32_t *extent;     /* SPAN_VIEW: end of the statements the view proved */
    uint32_t *limit;      /* the span end the decision was made for */
    uint32_t *child;      /* 1 + code index created by a LOAD_CONST, or 0 */
    uint32_t *owners;     /* declined-probe restoration buffers */
    py_edge_annotation *edges;
    uint8_t *layout, *claimed, *skip;
    /* Code objects a probe may create, restored when it is declined. */
    py_code *saved_codes;
    xxdecompiler_unit_code_result *saved_results;
    uint32_t *saved_indexes;
    size_t saved_count, saved_capacity;
    /* The one running probe of this code object. Its probes never nest: the
     * exception-free view owns no entries and the ordinary probe is silent.
     * A child definition recovered inside a probe runs its own probes. */
    py_code *view;
    const py_code *track;
    unsigned track_depth;
    uint32_t track_end, progress;
    bool silent;
    uint32_t attempts;
    bool refused;
} span_code;
struct py_open_spans
{
    span_code **codes;
    uint32_t *objects, *indexes; /* code constants sorted by object handle */
    size_t object_count;
    /* Code objects are stored in creation-tree preorder: [i, subtree[i]) is
     * code i with all its descendants, or subtree[i] is 0 when unproven. */
    uint32_t *subtree;
};
static bool protocol(const py_op *p)
{
    if (p->flags & (PY_SETUP | PY_GEN_SKIP | PY_GEN_EXPR | PY_ASYNC_FOR | PY_LEGACY_DEAD | PY_LEGACY_LOOP)) return true;
    switch (p->id)
    {
    case OP(POP_BLOCK): case OP(POP_EXCEPT): case OP(PUSH_EXC_INFO): case OP(RERAISE):
    case OP(WITH_EXCEPT_START): case OP(BEFORE_WITH): case OP(BEFORE_ASYNC_WITH):
    case OP(CHECK_EXC_MATCH): case OP(CHECK_EG_MATCH): case OP(JUMP_IF_NOT_EXC_MATCH):
    case OP(CLEANUP_THROW): case OP(END_ASYNC_FOR): case OP(SETUP_FINALLY): case OP(SETUP_WITH):
    case OP(SETUP_ASYNC_WITH): case OP(YIELD_VALUE): case OP(YIELD_FROM): case OP(SEND):
    case OP(GET_AWAITABLE): case OP(GET_AITER): case OP(GET_ANEXT): case OP(END_SEND):
    case OP(RETURN_GENERATOR): case OP(GEN_START): case OP(ASYNC_GEN_WRAP):
    case OP(JUMP_BACKWARD_NO_INTERRUPT): case OP(PREP_RERAISE_STAR):
        return true;
    default:
        return false;
    }
}
static bool supported(const py_code *c)
{
    return c->exception_count && c->exceptions && c->view.mode >= XXBYTE_PYTHON_MODE(3, 10)
        && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && !c->norm.generator && !c->genexpr
        && !(c->view.metadata.flags & (0x20u | 0x80u | 0x200u))
        && c->norm.count && c->norm.count <= PY_MAX_OPS && c->owners && c->edges && c->layout_nops
        && c->exception_claimed && c->block_at && c->loops && c->dominators;
}
static void *zeroed(py_source *s, size_t size)
{
    void *p = xdc_arena_alloc(&s->arena, size ? size : 1);
    if (p) memset(p, 0, size);
    return p;
}
/* Heap sort keeps the module's code-object lookup bounded without recursion. */
static void sift(uint32_t *objects, uint32_t *indexes, size_t root, size_t count)
{
    for (;;)
    {
        size_t child = 2 * root + 1;
        if (child >= count) return;
        if (child + 1 < count && objects[child + 1] > objects[child]) ++child;
        if (objects[root] >= objects[child]) return;
        uint32_t a = objects[root], b = indexes[root];
        objects[root] = objects[child]; indexes[root] = indexes[child];
        objects[child] = a; indexes[child] = b;
        root = child;
    }
}
static bool lookup_prepare(py_source *s)
{
    struct py_open_spans *o = s->open_spans;
    size_t count = s->count, cost = 64;
    for (size_t bits = count; bits; bits >>= 1) cost += 4 * count;
    if (s->work < cost) return false;
    s->work -= cost;
    o->objects = (uint32_t *)zeroed(s, count * sizeof(uint32_t));
    o->indexes = (uint32_t *)zeroed(s, count * sizeof(uint32_t));
    if (!o->objects || !o->indexes) return false;
    for (size_t i = 0; i < count; i++) o->objects[i] = s->codes[i].view.object, o->indexes[i] = (uint32_t)i;
    for (size_t i = count / 2; i-- > 0;) sift(o->objects, o->indexes, i, count);
    for (size_t i = count; i-- > 1;)
    {
        uint32_t a = o->objects[0], b = o->indexes[0];
        o->objects[0] = o->objects[i]; o->indexes[0] = o->indexes[i];
        o->objects[i] = a; o->indexes[i] = b;
        sift(o->objects, o->indexes, 0, i);
    }
    o->object_count = count;
    return true;
}
static uint32_t lookup(const struct py_open_spans *o, uint32_t object);
/* Prove the preorder layout of the creation tree, bottom up. */
static bool subtree_prepare(py_source *s)
{
    struct py_open_spans *o = s->open_spans;
    size_t count = s->count;
    o->subtree = (uint32_t *)zeroed(s, count * sizeof(uint32_t));
    if (!o->subtree) return false;
    for (size_t i = count; i-- > 0;)
    {
        const py_code *c = s->codes + i;
        uint32_t end = (uint32_t)i + 1, size = 1;
        bool proven = true;
        if (s->work < (size_t)c->view.metadata.const_count + 1) return false;
        s->work -= (size_t)c->view.metadata.const_count + 1;
        for (uint32_t slot = 0; proven && slot < c->view.metadata.const_count; slot++)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) { proven = false; break; }
            if (d.kind != XXBYTE_PYTHON_OBJECT_CODE) continue;
            uint32_t child = lookup(o, object);
            if (!child || child - 1 <= i || !o->subtree[child - 1]) { proven = false; break; }
            size += o->subtree[child - 1] - (child - 1);
            if (o->subtree[child - 1] > end) end = o->subtree[child - 1];
        }
        /* Children and their subtrees tile [i + 1, end) exactly. */
        o->subtree[i] = proven && size == end - (uint32_t)i ? end : 0;
    }
    return true;
}
/* 1 + the unique code index holding this constant, or 0. */
static uint32_t lookup(const struct py_open_spans *o, uint32_t object)
{
    size_t low = 0, high = o->object_count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        if (o->objects[middle] < object) low = middle + 1;
        else high = middle;
    }
    if (low == o->object_count || o->objects[low] != object
        || (low + 1 < o->object_count && o->objects[low + 1] == object)) return 0;
    return o->indexes[low] + 1;
}
/* Build the per-instruction proof once per code object. Returns NULL with
 * *ok false on a work/allocation limit, NULL with *ok true when the code is
 * not offered. */
static span_code *prepare(py_source *s, const py_code *c, size_t index, bool *ok)
{
    *ok = true;
    if (!supported(c) || index >= s->count) return NULL;
    if (!s->open_spans)
    {
        s->open_spans = (struct py_open_spans *)zeroed(s, sizeof(*s->open_spans));
        if (!s->open_spans) { *ok = false; return NULL; }
        s->open_spans->codes = (span_code **)zeroed(s, s->count * sizeof(span_code *));
        if (!s->open_spans->codes || !lookup_prepare(s) || !subtree_prepare(s)) { s->open_spans = NULL; *ok = false; return NULL; }
    }
    span_code *k = s->open_spans->codes[index];
    if (k) return k->refused ? NULL : k;
    const py_op *ops = c->norm.ops;
    size_t n = c->norm.count;
    /* Larger tables keep the ordinary path; the proof below is quadratic in entries. */
    if (c->exception_count > SPAN_ENTRIES) return NULL;
    size_t cost = 8 * n + c->exception_count * c->exception_count + 64;
    if (s->work < cost) { *ok = false; return NULL; }
    s->work -= cost;
    k = (span_code *)zeroed(s, sizeof(*k));
    if (!k) { *ok = false; return NULL; }
    k->open = (uint8_t *)zeroed(s, n);
    k->entered = (uint8_t *)zeroed(s, n);
    k->suite = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    k->decision = (uint8_t *)zeroed(s, n);
    k->zone = (uint8_t *)zeroed(s, n);
    k->extent = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    k->limit = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    k->child = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    k->owners = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    k->edges = (py_edge_annotation *)zeroed(s, n * sizeof(py_edge_annotation));
    k->layout = (uint8_t *)zeroed(s, n);
    k->claimed = (uint8_t *)zeroed(s, c->exception_count);
    k->skip = (uint8_t *)zeroed(s, n);
    k->view = (py_code *)zeroed(s, sizeof(py_code));
    uint32_t *low = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    uint32_t *high = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    uint32_t *cover = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    uint32_t *order = (uint32_t *)zeroed(s, (c->exception_count + 1) * sizeof(uint32_t));
    uint32_t *nest = (uint32_t *)zeroed(s, (c->exception_count + 1) * sizeof(uint32_t));
    uint32_t *queue = (uint32_t *)zeroed(s, n * sizeof(uint32_t));
    uint8_t *reach = (uint8_t *)zeroed(s, n);
    if (!k->open || !k->entered || !k->decision || !k->zone || !k->extent || !k->limit || !k->child || !k->owners || !k->edges
        || !k->layout || !k->claimed || !k->skip || !k->view || !k->suite || !low || !high || !cover || !order || !nest || !queue || !reach)
    {
        *ok = false;
        return NULL;
    }
    s->open_spans->codes[index] = k;
    k->refused = true; /* until the proof below completes */
    /* Ordinary reachability: handlers are entered only by the table. */
    size_t head = 0, tail = 0;
    queue[tail++] = 0;
    reach[0] = 1;
    while (head < tail)
    {
        uint32_t pc = queue[head++];
        const py_op *p = ops + pc;
        uint32_t next[2] = {PY_NO_INDEX, PY_NO_INDEX};
        if ((p->flags & PY_JUMP) && !(p->flags & PY_SETUP)) next[0] = p->target;
        if (!(p->flags & PY_STOP) && !((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP)) next[1] = pc + 1;
        for (unsigned i = 0; i < 2; i++)
            if (next[i] != PY_NO_INDEX)
            {
                /* A jump or fall-through outside the code is malformed input. */
                if (next[i] >= n) return NULL;
                if (!reach[next[i]]) reach[next[i]] = 1, queue[tail++] = next[i];
            }
    }
    if (!py_k58_handler_components(s, c, reach, queue)) { *ok = false; return NULL; }
    k->component = reach;
    /* The extent of a protected suite is the hull of every entry that shares
     * its handler. A table gap inside that hull is still inside the suite.
     * Entries never overlap; one suite has one depth and one lasti flag. */
    size_t suites = 0;
    for (size_t i = 0; i < n; i++) low[i] = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->first >= e->end || e->end > n || e->target >= n) return NULL;
        for (uint32_t pc = e->first; pc < e->end; pc++)
        {
            if (cover[pc]) return NULL;
            cover[pc] = (uint32_t)i + 1;
        }
        if (low[e->target] == PY_NO_INDEX) order[suites++] = e->target;
        else
            for (size_t j = 0; j < i; j++)
                if (c->exceptions[j].target == e->target)
                {
                    if (c->exceptions[j].depth != e->depth || c->exceptions[j].lasti != e->lasti
                        || c->exceptions[j].handler_items != e->handler_items) return NULL;
                    break;
                }
        if (e->first < low[e->target]) low[e->target] = e->first;
        if (e->end > high[e->target]) high[e->target] = e->end;
    }
    /* Outer suites first: by start, then by decreasing end. */
    for (size_t i = 1; i < suites; i++)
    {
        uint32_t t = order[i];
        size_t j = i;
        while (j && (low[order[j - 1]] > low[t] || (low[order[j - 1]] == low[t] && high[order[j - 1]] < high[t])))
            order[j] = order[j - 1], --j;
        order[j] = t;
    }
    {
        /* Suites nest or are disjoint; a partial overlap is not a source layout. */
        size_t top = 0, next = 0;
        for (uint32_t pc = 0; pc < n; pc++)
        {
            while (top && high[nest[top - 1]] <= pc) --top;
            while (next < suites && low[order[next]] == pc)
            {
                if (top && high[order[next]] > high[nest[top - 1]]) return NULL;
                nest[top++] = order[next++];
            }
            k->suite[pc] = top ? nest[top - 1] + 1 : 0;
        }
    }
    for (size_t i = 0; i < n; i++)
    {
        const py_op *p = ops + i;
        bool member = reach[i] && (reach[i] == 1 || k->suite[i] || c->view.mode == XXBYTE_PYTHON_MODE(3, 10))
            && low[i] == PY_NO_INDEX && !(c->exc_skip && c->exc_skip[i]) && !protocol(p)
            && p->restore_target == PY_NO_INDEX;
        if (member && k->suite[i])
        {
            /* Inside a suite: its own entry, or one of the release's
             * non-raising compiler edges in a line-dependent table gap. */
            if (cover[i]) member = c->exceptions[cover[i] - 1].target + 1 == k->suite[i];
            else if (p->id == OP(NOP)) member = c->view.mode >= XXBYTE_PYTHON_MODE(3, 11);
            else if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP) member = c->view.mode >= XXBYTE_PYTHON_MODE(3, 12);
            else member = c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && (p->flags & PY_POP) != 0;
        }
        k->open[i] = member;
        if ((p->flags & (PY_JUMP | PY_SETUP)) && p->target < n && reach[i] != reach[p->target]) k->entered[p->target] = 1;
        /* 3.13 threads a test that reaches a loop backedge into an inverted
         * test, except behind the uninterruptible end jump of a try/with
         * clause. Such a test marks a clause end the unprotected proofs do
         * not know; its statement stays with the protected recovery. */
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && (p->flags & PY_COND) && p->target > i && p->target < n
            && ops[p->target].id == OP(JUMP_BACKWARD)) k->open[i] = 0;
        if (p->id == OP(LOAD_CONST) && c->view.metadata.const_count > p->arg)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return NULL;
            if (d.kind == XXBYTE_PYTHON_OBJECT_CODE)
            {
                /* An unknown or shared code constant, or one whose creation
                 * subtree cannot be restored, keeps the span closed here. */
                uint32_t child = lookup(s->open_spans, object);
                const uint32_t *subtree = s->open_spans->subtree;
                if (child && child - 1 > index && subtree[child - 1] && subtree[child - 1] - (child - 1) <= SPAN_CHILDREN)
                    k->child[i] = child;
                else k->open[i] = 0;
            }
        }
    }
    k->refused = false;
    return k;
}
static uint32_t span_end(const py_code *c, const span_code *k, const uint32_t *subtree, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    uint32_t hi = pc, children = 0;
    bool jump = false;
    if (pc >= end || end > c->norm.count || !k->open[pc] || ops[pc].gen_gap || ops[pc].cleanup_gap || ops[pc].cleanup_copy_gap) return pc;
    while (hi < end && hi - pc < SPAN_OPS && k->open[hi] && k->suite[hi] == k->suite[pc] && !(hi > pc && k->entered[hi])
        && !ops[hi].gen_gap && !ops[hi].cleanup_gap && !ops[hi].cleanup_copy_gap)
    {
        if (k->child[hi])
        {
            children += subtree[k->child[hi] - 1] - (k->child[hi] - 1);
            if (children > SPAN_CHILDREN) break;
        }
        jump |= (ops[hi].flags & PY_JUMP) != 0;
        ++hi;
    }
    /* A marker in front of the next protected statement belongs to it. */
    while (hi > pc && ops[hi - 1].id == OP(NOP)) --hi;
    /* Straight-line statements need no region proof. */
    return jump ? hi : pc;
}
uint32_t py_open_span_end(py_source *s, const py_code *c, size_t index, uint32_t pc, uint32_t end, bool *ok)
{
    span_code *k = prepare(s, c, index, ok);
    return k ? span_end(c, k, s->open_spans->subtree, pc, end) : pc;
}
static bool save(py_source *s, const py_code *c, span_code *k, uint32_t pc, uint32_t hi)
{
    size_t n = c->norm.count, needed = 0;
    const uint32_t *subtree = s->open_spans->subtree;
    memcpy(k->owners, c->owners, n * sizeof(uint32_t));
    memcpy(k->edges, c->edges, n * sizeof(py_edge_annotation));
    memcpy(k->layout, c->layout_nops, n);
    memcpy(k->claimed, c->exception_claimed, c->exception_count);
    if (c->exc_skip) memcpy(k->skip, c->exc_skip, n); else memset(k->skip, 0, n);
    for (uint32_t j = pc; j < hi; j++)
        if (k->child[j]) needed += subtree[k->child[j] - 1] - (k->child[j] - 1);
    k->saved_count = 0;
    if (needed > SPAN_CHILDREN) return false;
    if (needed > k->saved_capacity)
    {
        k->saved_codes = (py_code *)xdc_arena_alloc(&s->arena, needed * sizeof(py_code));
        k->saved_results = (xxdecompiler_unit_code_result *)xdc_arena_alloc(&s->arena, needed * sizeof(xxdecompiler_unit_code_result));
        k->saved_indexes = (uint32_t *)xdc_arena_alloc(&s->arena, needed * sizeof(uint32_t));
        k->saved_capacity = 0;
        if (!k->saved_codes || !k->saved_results || !k->saved_indexes) return false;
        k->saved_capacity = needed;
    }
    for (uint32_t j = pc; j < hi; j++)
        if (k->child[j])
            for (uint32_t x = k->child[j] - 1; x < subtree[k->child[j] - 1]; x++)
            {
                k->saved_indexes[k->saved_count] = x;
                k->saved_codes[k->saved_count] = s->codes[x];
                k->saved_results[k->saved_count++] = s->result->code_objects[x];
            }
    return true;
}
static void restore(py_source *s, py_code *c, const span_code *k, uint32_t pc, uint32_t hi,
    const xxdecompiler_unit_code_result *result)
{
    size_t n = c->norm.count;
    memcpy(c->owners, k->owners, n * sizeof(uint32_t));
    memcpy(c->edges, k->edges, n * sizeof(py_edge_annotation));
    memcpy(c->layout_nops, k->layout, n);
    memcpy(c->exception_claimed, k->claimed, c->exception_count);
    if (c->exc_skip) memcpy(c->exc_skip, k->skip, n);
    (void)pc;
    (void)hi;
    for (size_t j = 0; j < k->saved_count; j++)
    {
        s->codes[k->saved_indexes[j]] = k->saved_codes[j];
        s->result->code_objects[k->saved_indexes[j]] = k->saved_results[j];
    }
    *c->result = *result;
}
/* One private recovery of [pc, hi). The view is a complete copy; `open`
 * removes every exception fact from it. */
static bool run(py_source *s, const py_code *c, span_code *o, size_t index, uint32_t pc, uint32_t hi,
    py_expr **stack, py_loop *loop, unsigned depth, bool open)
{
    py_code *view = o->view;
    size_t top = 0;
    *view = *c;
    view->first = view->last = NULL;
    view->seen_return = false;
    view->return_value = NULL;
    if (open)
    {
        view->exception_count = 0;
        view->exceptions = NULL;
        view->exc_skip = NULL;
        view->exception_claimed = NULL;
        view->tries = NULL;
        view->stars = NULL;
        view->cleanups = NULL;
    }
    o->track = view;
    o->track_depth = depth;
    o->track_end = hi;
    o->progress = pc;
    o->silent = !open;
    bool ok = py_recover_range(s, view, index, pc, hi, stack, &top, loop, depth) && !top
        && !view->parallel_assignment && !c->result->reason[0];
    o->track = NULL;
    o->silent = false;
    return ok;
}
/* A run inside a protected suite is a statement run of that suite only while
 * the suite's own region is being recovered: the frame is then the suite
 * body. At the first instruction of a not yet entered try/with statement the
 * same instructions are the statement itself and stay with its region proof. */
static bool suite_entered(py_source *s, const py_code *c, uint32_t suite, uint32_t pc, bool handler)
{
    if (!suite) return !handler || py_k58_handler_active(s, c, suite, pc);
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->dispatch == suite - 1) return r->active;
    }
    for (const struct py_cleanup_region *r = c->cleanups; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->dispatch == suite - 1) return r->active;
    }
    return py_k58_handler_active(s, c, suite, pc);
}
uint32_t py_open_span(py_source *s, py_code *c, size_t index, uint32_t pc, uint32_t end,
    py_expr **stack, py_loop *loop, unsigned depth)
{
    span_code *k = s->open_spans && index < s->count ? s->open_spans->codes[index] : NULL;
    /* The top frame of a running probe records its statement boundaries. */
    if (k && k->track == c && k->track_depth == depth && k->track_end == end && pc > k->progress) k->progress = pc;
    if (!c->exception_count || (k && (k->silent || k->track))) return 0;
    if (depth > SPAN_DEPTH || c->parallel_assignment || c->seen_return || c->result->reason[0]) return 0;
    bool ok;
    k = prepare(s, c, index, &ok);
    if (!ok) return PY_NO_INDEX;
    if (!k || !k->open[pc] || !suite_entered(s, c, k->suite[pc], pc, k->component[pc] > 1)) return 0;
    span_code *o = k;
    uint32_t hi = span_end(c, k, s->open_spans->subtree, pc, end);
    if (hi == pc) return 0;
    /* The open view strips exception regions. If a jump at its end
     * skips a protected arm, recovering this prefix independently would
     * make the following try unconditional. Keep the whole branch. */
    if (hi < end && (c->norm.ops[hi - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
        && c->norm.ops[hi - 1].target > hi && c->norm.ops[hi - 1].target <= end)
        return 0;
    if (k->zone[pc]) return 0;
    if (k->limit[pc] != hi) k->decision[pc] = SPAN_UNKNOWN;
    if (k->decision[pc] == SPAN_DECLINED) return 0;
    if (k->attempts >= SPAN_CAP) return 0;
    ++k->attempts;
    xxdecompiler_unit_code_result saved = *c->result;
    uint32_t stop = hi;
    if (k->decision[pc] == SPAN_UNKNOWN)
    {
        k->limit[pc] = hi;
        /* The established recovery keeps every statement it already proves. */
        if (!save(s, c, k, pc, hi)) return s->arena.status == XXDECOMPILER_OK ? 0 : PY_NO_INDEX;
        bool base = run(s, c, k, index, pc, hi, stack, loop, depth, false);
        uint32_t reached = base ? hi : o->progress;
        restore(s, c, k, pc, hi, &saved);
        if (!s->work || s->arena.status != XXDECOMPILER_OK) return PY_NO_INDEX;
        if (reached > pc)
        {
            /* Leave [pc, reached) to the ordinary path, also in nested frames. */
            memset(k->zone + pc, 1, reached - pc);
            return 0;
        }
        if (!save(s, c, k, pc, hi)) return s->arena.status == XXDECOMPILER_OK ? 0 : PY_NO_INDEX;
        if (!run(s, c, k, index, pc, hi, stack, loop, depth, true))
        {
            stop = o->progress;
            restore(s, c, k, pc, hi, &saved);
            if (!s->work || s->arena.status != XXDECOMPILER_OK) return PY_NO_INDEX;
            if (stop <= pc) { k->decision[pc] = SPAN_DECLINED; return 0; }
        }
        else
        {
            k->decision[pc] = SPAN_VIEW;
            k->extent[pc] = hi;
            goto adopt;
        }
        k->decision[pc] = SPAN_VIEW;
        k->extent[pc] = stop;
    }
    else stop = k->extent[pc];
    /* Replay the proven prefix deterministically. */
    if (!save(s, c, k, pc, hi)) return s->arena.status == XXDECOMPILER_OK ? 0 : PY_NO_INDEX;
    if (stop <= pc || stop > hi || !run(s, c, k, index, pc, stop, stack, loop, depth, true))
    {
        restore(s, c, k, pc, hi, &saved);
        if (!s->work || s->arena.status != XXDECOMPILER_OK) return PY_NO_INDEX;
        k->decision[pc] = SPAN_DECLINED;
        return 0;
    }
adopt:
    {
        /* Scalar recovery state continues from the view; the exception facts
         * and the statement list stay those of the real code object. */
        py_code *view = o->view;
        py_stmt *first = c->first, *last = c->last;
        view->exception_count = c->exception_count;
        view->exceptions = c->exceptions;
        view->exc_skip = c->exc_skip;
        view->exception_claimed = c->exception_claimed;
        view->tries = c->tries;
        view->stars = c->stars;
        view->cleanups = c->cleanups;
        if (last) last->next = view->first;
        if (first) view->first = first;
        if (!view->last) view->last = last;
        *c = *view;
        return k->extent[pc];
    }
}
/* 3.12: two unconditional jumps share one straight effectful tail that runs
 * into the first of two adjacent `return None` copies, and more code follows
 * the second copy (an outer else arm). Recovery spells that arm with explicit
 * returns, for which the compiler clones the tail per arm. The detached path
 * refuses this history (py_binding_shared_history); a module body recovered
 * through open spans publishes the same function at its creation site, so
 * the refusal has to hold there as well. It is checked where a body is
 * published at its creation site, which leaves the detached path as it was. */
bool py_open_span_site(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 12) || c->norm.count < 6) return true;
    for (uint32_t r = 0; r + 4 < c->norm.count; r++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) { py_reason(c->result, NULL, "source node/allocation/work limit"); return false; }
        --s->work;
        if (ops[r].id != OP(LOAD_CONST) || ops[r + 1].id != OP(RETURN_VALUE) || ops[r + 2].id != OP(LOAD_CONST)
            || ops[r + 3].id != OP(RETURN_VALUE) || ops[r].arg != ops[r + 2].arg
            || ops[r + 4].id == OP(PUSH_EXC_INFO) || (ops[r + 4].flags & (PY_GEN_SKIP | PY_LEGACY_DEAD))) continue;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[r].arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) continue;
        for (uint32_t j = 0; j < r; j++)
        {
            const py_op *jump = ops + j;
            if ((jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP || jump->target <= j || jump->target >= r) continue;
            bool linear = true, shared = false;
            if (s->work < (size_t)r - j) { py_reason(c->result, NULL, "source node/allocation/work limit"); return false; }
            s->work -= (size_t)r - j;
            for (uint32_t x = jump->target; x < r; x++)
                if (ops[x].flags & (PY_JUMP | PY_SETUP | PY_STOP)) linear = false;
            for (uint32_t x = j + 1; linear && x < jump->target; x++)
                /* An elif's failed test can share the same tail as the
                 * preceding arm's unconditional join. Its explicit-return
                 * spelling clones that tail by the same compiler rule. */
                shared |= (ops[x].flags & PY_JUMP) && !(ops[x].flags & PY_SETUP) && ops[x].target == jump->target;
            if (linear && shared)
            {
                /* The wording of py_binding_shared_history: one history, one diagnostic. */
                py_reason(c->result, ops + r, "detached imported call has a shared effectful tail before adjacent implicit returns");
                return false;
            }
        }
    }
    return true;
}
bool py_open_span_guards(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 13) || !c->exception_count || !c->edges || c->norm.count < 3) return true;
    for (uint32_t pc = 1; pc + 1 < c->norm.count; pc++)
    {
        if (!s->work) { py_reason(c->result, NULL, "source node/allocation/work limit"); return false; }
        --s->work;
        const py_op *a = ops + pc, *b = a + 1;
        if (a->id != OP(JUMP_BACKWARD) || b->id != OP(JUMP_BACKWARD) || a->target != b->target || a->target >= pc
            || c->edges[pc].kind != PY_EDGE_CONTINUE || c->edges[pc + 1].kind != PY_EDGE_LATCH) continue;
        for (uint32_t j = a->target; j < pc; j++)
        {
            if (!s->work) { py_reason(c->result, NULL, "source node/allocation/work limit"); return false; }
            --s->work;
            if ((ops[j].flags & PY_COND) && ops[j].target == pc + 1)
            {
                py_reason(c->result, a, "protected loop tail keeps an unproven clause-end latch");
                return false;
            }
        }
    }
    return true;
}
