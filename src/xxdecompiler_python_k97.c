/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* K97: 3.10-3.13 unverified objects of real compiled files.
 *
 * Latch joins. In a loop body the compiler threads every jump that reaches
 * an unconditional jump to the loop header (the latch) to the header
 * itself. An if arm whose last statement is a try therefore leaves through
 * the try's own jump to the header (3.10: "JUMP_ABSOLUTE header" at the end
 * of the protected body and at the end of every handler), while the false
 * edge of the test reaches a separate latch copy. The arm's region was
 * recovered by the unchanged try proofs; the join proofs of the if statement
 * refused it because no normal path of the arm reaches the join
 * instruction. py_k97_latch_join accepts the join when every normal path of
 * the arm reaches the join or a jump to the header (both are the same
 * transfer: the end of the loop body) or a return/raise. Nothing is
 * admitted here: the arm, its exits and the latch copies are recovered and
 * claimed by the existing recoveries. */
#include "xxdecompiler_python_k97.h"
#include "xxdecompiler_support.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_f1.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static bool k97_release(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 13);
}

static bool k97_jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP;
}

bool py_k97_latch_join(py_source *s, const py_code *c, uint32_t first, uint32_t end, uint32_t join, const py_loop *loop)
{
    uint8_t seen[XDC_GRAPH_MAX_BLOCKS] = {0};
    uint32_t queue[XDC_GRAPH_MAX_BLOCKS];
    size_t head = 0, tail = 0;
    bool reached = false;
    if (!k97_release(c) || !c->exception_count || !loop || first >= end || end > c->norm.count
        || join >= c->norm.count || loop->header >= c->norm.count || !c->block_count
        || c->block_count > XDC_GRAPH_MAX_BLOCKS) return false;
    const py_op *ops = c->norm.ops;
    /* The join is a latch copy: an unconditional jump backward to the header. */
    if (!k97_jump(ops + join) || ops[join].target != loop->header || loop->header >= join) return false;
    /* The compiler threads an unconditional jump to an unconditional jump:
     * a latch copy is entered by fallthrough or conditional jumps only. */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!s->work) return false;
        --s->work;
        if (k97_jump(ops + pc) && ops[pc].target == join) return false;
    }
    queue[tail++] = c->block_at[first];
    seen[queue[0]] = 1;
    while (head < tail)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t block = queue[head++];
        uint32_t next = block + 1 < c->block_count ? c->block_first[block + 1] : (uint32_t)c->norm.count;
        if (!next || next <= c->block_first[block]) return false;
        if (join >= c->block_first[block] && join < next) return false; /* the join is not a block of its own */
        const py_op *op = ops + next - 1;
        if (op->flags & PY_STOP)
        {
            if (op->id != OP(RETURN_VALUE) && op->id != OP(RAISE_VARARGS)) return false;
            continue;
        }
        uint32_t successors[2] = {next, PY_NO_INDEX};
        if (op->flags & PY_JUMP)
        {
            successors[0] = op->target;
            if (op->flags & PY_COND) successors[1] = next;
        }
        for (unsigned i = 0; i < 2; i++)
        {
            uint32_t pc = successors[i];
            if (pc == PY_NO_INDEX) continue;
            if (pc == join) { reached = true; continue; }
            /* A threaded latch: only an unconditional jump of the arm reaches the header. */
            if (pc == loop->header && i == 0 && k97_jump(op)) { reached = true; continue; }
            if (pc < first || pc >= end) return false;
            uint32_t target = c->block_at[pc];
            if (!seen[target])
            {
                if (tail == XDC_GRAPH_MAX_BLOCKS) return false;
                seen[target] = 1;
                queue[tail++] = target;
            }
        }
    }
    return reached;
}

/* Setup marker of a try whose body starts with "while True:" (3.11-3.13).
 * The compiler emits the try's NOP before the protected range and the
 * loop's own NOP as the first protected instruction; the loop latch jumps
 * behind that NOP (to the first body instruction). The table proof refuses
 * a covered NOP at the first instruction of a recovered try, which is right
 * for the try's own marker; this is the loop marker instead when the
 * instruction before it is an uncovered NOP (the try marker, checked by the
 * caller) and an unconditional backward jump of the protected range
 * targets the instruction behind it. */
bool py_k97_forever_marker(py_source *s, const py_code *c, uint32_t pc)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !pc || pc + 1 >= c->norm.count) return false;
    const py_op *ops = c->norm.ops;
    if (ops[pc].id != OP(NOP) || ops[pc - 1].id != OP(NOP)) return false;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!s->work) return false;
        --s->work;
        if (r->first != pc || r->protected_end > c->norm.count) continue;
        for (uint32_t j = pc + 1; j < r->protected_end; j++)
        {
            if (!s->work) return false;
            --s->work;
            if (k97_jump(ops + j) && ops[j].target == pc + 1 && ops[j].id == OP(JUMP_BACKWARD)) return true;
        }
    }
    return false;
}

/* K42's redirect of conditional jumps to cloned implicit "return None"
 * copies (py_clone_exits, 3.10/3.11) in code that owns exception handling.
 * The redirect is the same as in unprotected code; the revalidation adds:
 * no redirected jump, no original copy and no chosen copy lies inside an
 * exception entry (3.11 table, 3.10 block-stack entries), so the jump and
 * both exits run with the same (empty) protection state, and the dataflow
 * proof (stack depths, exception edges included) accepts the edited
 * instructions. Every copy keeps its line rule (checked by the caller). */
bool py_k97_clone_revalidate(const xxbyte_python_code_view *view, const py_norm *n, const uint8_t *implicit,
    const uint32_t *sources, const uint32_t *copies, unsigned count)
{
    xdc_arena scratch;
    py_cfg graph;
    xxdecompiler_unit_code_result probe;
    if (view->mode != XXBYTE_PYTHON_MODE(3, 10) && view->mode != XXBYTE_PYTHON_MODE(3, 11)) return false;
    for (uint32_t j = 1; j < n->count; j++)
        if (implicit[j] && !implicit[j - 1] && n->ops[j - 1].id == XXBYTE_PYTHON_ID_POP_EXCEPT)
            for (uint32_t k = j + 1; k < n->count; k++)
                if ((n->ops[k].flags & PY_JUMP) && n->ops[k].target < j) return false;
    memset(&probe, 0, sizeof(probe));
    memset(&graph, 0, sizeof(graph));
    xdc_arena_init(&scratch, 64u * 1024u * 1024u);
    bool ok = py_graphs(view, n, &scratch, &graph, &probe);
    if (ok) ok = py_dataflow(view, n, &graph, &scratch, &probe) && graph.normal.reducible;
    if (ok)
        for (size_t j = 0; j < graph.normal.count; j++)
            if (!graph.flow_reachable[j] && !(n->ops[graph.blocks[j].first].flags & PY_LEGACY_DEAD)) ok = false;
    for (unsigned i = 0; ok && i < count; i++)
    {
        /* Only tests that run before any protected code: a test after a try
         * shares its exit copies with the try's own fall-off exits. */
        for (size_t e = 0; ok && e < graph.exception_count; e++)
            if (sources[i] >= graph.exceptions[e].first) ok = false;
        uint32_t at[3] = {sources[i], copies[i], n->ops[sources[i]].target};
        for (size_t e = 0; ok && e < graph.exception_count; e++)
            for (unsigned k = 0; k < 3; k++)
            {
                const py_exception *x = graph.exceptions + e;
                if (at[k] + 1 >= n->count || (at[k] + 1 >= x->first && at[k] < x->end)) { ok = false; break; }
            }
    }
    xdc_graph_free(&graph.normal);
    xdc_arena_free(&scratch);
    return ok && !probe.reason[0];
}

/* "return value" from a for loop that runs inside a try/with (3.10-3.13):
 * SWAP 2 (3.10: ROT_TWO); POP_TOP pops the loop's iterator under the
 * returned value, then the protected return sequence of the enclosing try
 * or with follows (POP_BLOCK and finally/exit copies) and ends in
 * RETURN_VALUE. The unprotected and the loop-encloses-try forms are proven
 * elsewhere (K42, py_protected_loop_return, K71); here the loop is the
 * innermost one (no parent), the loop header and the iterator pop are
 * covered by entries with the same handler, nothing jumps into the pop, and the sequence after
 * it is straight-line up to the RETURN_VALUE (the existing protected-return
 * recovery then claims or refuses it). */
bool py_k97_for_return(py_source *s, const py_code *c, const py_loop *loop, uint32_t pc, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (!k97_release(c) || !loop || loop->form != 1 || loop->parent || !c->exception_count
        || pc <= loop->header || pc + 2 >= end || end > c->norm.count || pc + 1 >= loop->normal_exit
        || ops[loop->header].id != OP(FOR_ITER) || ops[pc].id != OP(SWAP) || ops[pc].arg != 2
        || ops[pc + 1].id != OP(POP_TOP)) return false;
    uint32_t handler = PY_NO_INDEX;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        if (!s->work) return false;
        --s->work;
        const py_exception *e = c->exceptions + i;
        if (e->first <= loop->header && e->end > loop->header) handler = e->target;
        if (e->target >= pc && e->target <= pc + 1) return false;
    }
    bool covered = false; /* 3.12+ split the header's entry around unprotected jumps */
    for (size_t i = 0; handler != PY_NO_INDEX && i < c->exception_count; i++)
        if (c->exceptions[i].target == handler && c->exceptions[i].first <= pc && c->exceptions[i].end > pc + 1) covered = true;
    if (!covered) return false;
    for (uint32_t at = 0; at < c->norm.count; at++)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[at].flags & (PY_JUMP | PY_SETUP)) && ops[at].target >= pc && ops[at].target <= pc + 2) return false;
    }
    for (uint32_t at = pc + 2; at < end && at < pc + 66; at++)
    {
        if (!s->work) return false;
        --s->work;
        if (ops[at].id == OP(RETURN_VALUE)) return true;
        if (ops[at].flags & (PY_JUMP | PY_STOP | PY_COND | PY_SETUP)) return false;
        for (uint32_t k = 0; k < c->norm.count; k++)
        {
            if (!s->work) return false;
            --s->work;
            if ((ops[k].flags & (PY_JUMP | PY_SETUP)) && ops[k].target == at && at != pc + 2) return false;
        }
    }
    return false;
}

/* 3.12/3.13 coroutines: the after-try continuation [source, dispatch) of a
 * try whose body awaits ends with the await's hidden throw stub
 * (CLEANUP_THROW and its jump back, PY_GEN_SKIP machinery proven by the
 * generator recognizer). A handler's inlined copy of the continuation has
 * no stub; compare up to the last source instruction. */
uint32_t py_k97_tail_limit(const py_code *c, uint32_t source, uint32_t dispatch)
{
    uint32_t limit = dispatch;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || dispatch > c->norm.count) return dispatch;
    while (limit > source && (c->norm.ops[limit - 1].flags & PY_GEN_SKIP)) --limit;
    return limit;
}

/* 3.12/3.13: an exception entry that covers only proven await-throw stub
 * machinery (PY_GEN_SKIP: CLEANUP_THROW and its jump back) protects no
 * source statement; it does not extend a try suite's protected bound. */
bool py_k97_stub_entry(const py_code *c, const py_exception *e)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || e->first >= e->end || e->end > c->norm.count) return false;
    for (uint32_t pc = e->first; pc < e->end; pc++)
        if (!(c->norm.ops[pc].flags & PY_GEN_SKIP)) return false;
    return true;
}

bool py_k97_covered_exit(const py_code *c, const struct py_try_region *r, uint32_t protected_end)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 11) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || protected_end <= r->first || protected_end != r->dispatch || protected_end > c->norm.count) return false;
    /* Only the body's own exit: the covered range ends at the handler and the
     * jump goes back out of the try (a loop latch). A covered jump of an inner
     * statement (a with's normal exit) targets the try's uncovered exit jump
     * after the inner cleanup, or a threaded copy of it. */
    const py_op *last = c->norm.ops + protected_end - 1;
    if (!k97_jump(last) || last->target >= r->first) return false;
    for (size_t i = 0; i < c->exception_count; i++)
    {
        const py_exception *e = c->exceptions + i;
        if (e->first < protected_end && protected_end <= e->end && e->target == r->dispatch) return true;
    }
    return false;
}

int py_k97_marked_return(py_source *s, const py_code *c, uint32_t origin)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)
        || !origin || origin >= c->norm.count || c->norm.ops[origin - 1].id != OP(NOP)
        || c->norm.ops[origin - 1].raw.id != OP(NOP)) return 0; /* a real NOP, not a generator op made a NOP (END_ASYNC_FOR) */
    /* The marker follows the try: an entry that covers it is not a try's layout. */
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].first < origin && origin - 1 < c->exceptions[i].end) return 2;
    int own = py_f1_same_line(s, c, origin, origin);
    if (own != 1) return 2;
    int same = py_f1_same_line(s, c, origin, origin - 1);
    return same == 0 ? 1 : 2;
}
