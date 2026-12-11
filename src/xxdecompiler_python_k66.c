/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k66.h"
#include "xxdecompiler_python_k92.h" /* K92 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
/* Instructions a 3.10 small exit may hold before the compiler copies it. */
#define K66_COPY_SIZE 4u

static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool limit(const py_code *c)
{
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
static bool none_at(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
static bool unconditional(const py_op *p)
{
    return p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE);
}
static bool terminal(const py_op *p)
{
    return p->raw.id == OP(RETURN_VALUE) || p->raw.id == OP(RAISE_VARARGS) || p->raw.id == OP(RERAISE);
}
/* Target index of a raw jump of the input, read from its own operand: protocol
 * views may retarget or add targets to normalized operations. */
static uint32_t jt(const py_code *c, const py_op *p)
{
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return PY_NO_INDEX;
    uint64_t offset = p->raw.operands[0].value;
    if (offset >= c->view.metadata.code_size || (offset & 1)) return PY_NO_INDEX;
    return c->norm.offsets[offset / 2];
}
static bool branch(const py_code *c, const py_op *p)
{
    return jt(c, p) < c->norm.count;
}
/* The jump at pc ends a try body or a handler: POP_BLOCK; JUMP,
 * POP_EXCEPT; JUMP, or POP_EXCEPT; LOAD_CONST None; STORE x; DELETE x; JUMP. */
static bool protected_exit(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (!pc || pc >= c->norm.count || !unconditional(ops + pc)) return false;
    uint32_t before = ops[pc - 1].raw.id;
    if (before == OP(POP_BLOCK) || before == OP(POP_EXCEPT)) return true;
    if (pc < 4 || ops[pc - 4].raw.id != OP(POP_EXCEPT) || !none_at(s, c, pc - 3)) return false;
    uint32_t store = ops[pc - 2].raw.id, erase = ops[pc - 1].raw.id;
    return ((store == OP(STORE_FAST) && erase == OP(DELETE_FAST)) || (store == OP(STORE_NAME) && erase == OP(DELETE_NAME))
            || (store == OP(STORE_DEREF) && erase == OP(DELETE_DEREF)) || (store == OP(STORE_GLOBAL) && erase == OP(DELETE_GLOBAL)))
        && ops[pc - 2].raw_arg == ops[pc - 1].raw_arg;
}
/* End (inclusive) of the return run that starts at first: no label after
 * first, no branch, a RETURN_VALUE within max instructions. PY_NO_INDEX if
 * none. Raising blocks stay jump targets (assert False behind a try). */
static uint32_t terminal_run(const py_code *c, const uint8_t *label, uint32_t first, uint32_t max)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = first; pc < c->norm.count && pc - first < max; pc++)
    {
        if (pc > first && label[pc]) return PY_NO_INDEX;
        if (ops[pc].raw.id == OP(RETURN_VALUE)) return pc;
        if (terminal(ops + pc)) return PY_NO_INDEX;
        if (branch(c, ops + pc)) return PY_NO_INDEX;
    }
    return PY_NO_INDEX;
}
/* 3.10 context-manager normal exit: POP_BLOCK; LOAD_CONST None; DUP_TOP;
 * DUP_TOP; CALL_FUNCTION 3; POP_TOP. Returns the index behind it or PY_NO_INDEX. */
static uint32_t with_exit(py_source *s, const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (pc > c->norm.count || c->norm.count - pc < 6) return PY_NO_INDEX;
    if (ops[pc].raw.id != OP(POP_BLOCK) || !none_at(s, c, pc + 1) || ops[pc + 2].raw.id != OP(DUP_TOP)
        || ops[pc + 3].raw.id != OP(DUP_TOP) || ops[pc + 4].raw.id != OP(CALL_FUNCTION) || ops[pc + 4].raw_arg != 3
        || ops[pc + 5].raw.id != OP(POP_TOP)) return PY_NO_INDEX;
    return pc + 6;
}
static bool exits310(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    size_t count = c->norm.count;
    if (!count) return true;
    uint8_t *label = xdc_arena_alloc(&s->arena, count);
    uint32_t *edges = xdc_arena_alloc(&s->arena, count * sizeof(*edges));
    if (!label || !edges) return limit(c);
    memset(label, 0, count);
    memset(edges, 0, count * sizeof(*edges));
    for (uint32_t pc = 0; pc < count; pc++)
    {
        if (!tick(s)) return limit(c);
        if (!branch(c, ops + pc)) continue;
        if (jt(c, ops + pc) >= count) return true; /* malformed targets belong to other admission */
        label[jt(c, ops + pc)] = 1;
        if (!(ops[pc].flags & PY_SETUP) && edges[jt(c, ops + pc)] < UINT32_MAX) ++edges[jt(c, ops + pc)];
    }
    for (uint32_t pc = 0; pc < count; pc++)
    {
        if (!tick(s)) return limit(c);
        if (!branch(c, ops + pc) || (ops[pc].flags & PY_SETUP)) continue;
        uint32_t target = jt(c, ops + pc);
        /* 3.10 spells every forward unconditional jump JUMP_FORWARD. */
        if (ops[pc].raw.id == OP(JUMP_ABSOLUTE) && target > pc)
        {
            py_reason(c->result, ops + pc, "3.10 forward jump is spelled JUMP_ABSOLUTE; the compiler emits JUMP_FORWARD");
            return false;
        }
        if (target && unconditional(ops + target)
            && (ops[target - 1].raw.id == OP(POP_BLOCK) || ops[target - 1].raw.id == OP(POP_EXCEPT)))
        {
            py_reason(c->result, ops + pc, "jump enters the exit jump of a protected block; the compiler keeps it in one block");
            return false;
        }
        if (!protected_exit(s, c, pc)) continue;
        if (terminal_run(c, label, target, K66_COPY_SIZE) != PY_NO_INDEX)
        {
            py_reason(c->result, ops + pc, "protected exit jump targets a small terminal block that the compiler copies");
            return false;
        }
        uint32_t behind = with_exit(s, c, target);
        if (behind == PY_NO_INDEX) continue;
        bool shared = edges[target] > 1 || (target && !(ops[target - 1].flags & PY_STOP) && !unconditional(ops + target - 1));
        uint32_t run;
        for (run = target + 1; run < behind; run++)
            if (label[run]) break;
        if (run == behind && shared && terminal_run(c, label, behind, K66_COPY_SIZE) != PY_NO_INDEX)
        {
            py_reason(c->result, ops + pc, "shared context-manager exit without a line number is copied for each predecessor");
            return false;
        }
    }
    return true;
}
/* ---- 3.9/3.10 static block stack -------------------------------------
 * The compiler's frame-block stack is static: every reachable instruction
 * has one value-stack depth and one block stack. SETUP_FINALLY/SETUP_WITH/
 * SETUP_ASYNC_WITH push a block at the current level; their handler starts
 * with an EXCEPT_HANDLER block at that level and six values above it.
 * POP_BLOCK closes a setup block at its level (or one above for a saved
 * return value); POP_EXCEPT closes a handler block with exactly the saved
 * exception above its level (one more only behind ROT_FOUR); END_ASYNC_FOR
 * closes a handler block from its entry depth; a return leaves no block. */
enum { K66_SETUP = 1, K66_HANDLER = 2, K66_LOOP = 3 /* K74: a 3.6/3.7 SETUP_LOOP block */, K66_MAX_BLOCKS = 20 };
typedef struct k66_block
{
    uint32_t kind, level, parent, height;
    uint32_t origin; /* K74: the SETUP_LOOP operation of a loop block */
} k66_block;
typedef struct k66_walk
{
    py_source *s;
    const py_code *c;
    int32_t *depth;
    uint32_t *stack, *queue, queued;
    k66_block *blocks;
    uint32_t used, capacity;
    uint32_t *touched, marked; /* local walks: instructions to reset */
} k66_walk;
static bool walk_refuse(k66_walk *w, uint32_t pc, const char *reason)
{
    py_reason(w->c->result, pc < w->c->norm.count ? w->c->norm.ops + pc : NULL, reason);
    return false;
}
static bool same_stack(k66_walk *w, uint32_t a, uint32_t b)
{
    for (unsigned n = 0; n <= K66_MAX_BLOCKS + 1; n++)
    {
        if (a == b) return true;
        if (a == PY_NO_INDEX || b == PY_NO_INDEX) return false;
        const k66_block *x = w->blocks + a, *y = w->blocks + b;
        if (x->kind != y->kind || x->level != y->level || x->height != y->height) return false;
        if (x->kind == K66_LOOP && x->origin != y->origin) return false; /* K74: two loops are two block stacks */
        a = x->parent; b = y->parent;
    }
    return false;
}
static uint32_t push_block(k66_walk *w, uint32_t parent, uint32_t kind, uint32_t level)
{
    uint32_t height = parent == PY_NO_INDEX ? 1 : w->blocks[parent].height + 1;
    if (height > K66_MAX_BLOCKS || w->used >= w->capacity) return PY_NO_INDEX - 1;
    w->blocks[w->used] = (k66_block) { kind, level, parent, height, PY_NO_INDEX };
    return w->used++;
}
/* 1 queued or equal, 0 refused (reason set). */
static bool enter(k66_walk *w, uint32_t from, uint32_t pc, int64_t depth, uint32_t stack)
{
    if (stack == PY_NO_INDEX - 1) return walk_refuse(w, from, "block stack exceeds the compiler's static nesting limit");
    if (pc >= w->c->norm.count) return walk_refuse(w, from, "block-stack walk leaves the code");
    if (depth < 0 || depth > (int64_t)w->c->view.metadata.stacksize)
        return walk_refuse(w, from, "block-stack walk value depth is outside the code's stack size");
    if (w->depth[pc] < 0)
    {
        w->depth[pc] = (int32_t)depth;
        w->stack[pc] = stack;
        w->queue[w->queued++] = pc;
        if (w->touched) w->touched[w->marked++] = pc;
        return true;
    }
    if (w->depth[pc] != depth || !same_stack(w, w->stack[pc], stack))
        return walk_refuse(w, pc, "instruction is reached with two different block stacks or value depths");
    return true;
}
enum { K66_OK = 1, K66_REFUSED = 0, K66_UNKNOWN = 2 };
/* Process the queue. A local walk starts at one except handler with an
 * unknown frame around it: constructs that depend on that frame end the
 * local walk without a verdict, and a closed root handler stops the path. */
static int run(k66_walk *w, const uint8_t *label, bool legacy, bool local)
{
    py_source *s = w->s;
    const py_code *c = w->c;
    const py_op *ops = c->norm.ops;
    size_t count = c->norm.count;
    while (w->queued)
    {
        if (!tick(s)) return limit(c) ? K66_OK : K66_REFUSED;
        uint32_t pc = w->queue[--w->queued];
        const py_op *p = ops + pc;
        int64_t depth = w->depth[pc];
        uint32_t stack = w->stack[pc], id = p->raw.id;
        const k66_block *top = stack == PY_NO_INDEX ? NULL : w->blocks + stack;
        xxbyte_python_stack_info fall, taken;
        if (xxbyte_python_stack_effect(c->view.mode, &p->raw, 0, &fall) != XXBYTE_STATUS_OK
            || xxbyte_python_stack_effect(c->view.mode, &p->raw, 1, &taken) != XXBYTE_STATUS_OK)
            return K66_UNKNOWN; /* no exact model for this opcode: leave admission unchanged */
        if ((uint64_t)depth < fall.minimum_depth)
            return local ? K66_UNKNOWN : walk_refuse(w, pc, "block-stack walk value stack underflows");
        if (local && (id == OP(BEGIN_FINALLY) || id == OP(CALL_FINALLY) || id == OP(POP_FINALLY)
                || id == OP(WITH_CLEANUP_START) || id == OP(WITH_CLEANUP_FINISH)
                || (legacy && (id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH)))))
            return K66_UNKNOWN;
        if (id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH))
        {
            /* SETUP_WITH replaces the manager by __exit__ below its level;
             * SETUP_ASYNC_WITH sets its level under the awaited result. */
            int64_t level = id == OP(SETUP_ASYNC_WITH) ? depth - 1 : depth;
            if (level < 0 || jt(c, p) >= count) return walk_refuse(w, pc, "block setup has no exact level or handler");
            if (!enter(w, pc, jt(c, p), depth + taken.net, push_block(w, stack, K66_HANDLER, (uint32_t)level))
                || !enter(w, pc, pc + 1, depth + fall.net, push_block(w, stack, K66_SETUP, (uint32_t)level))) return K66_REFUSED;
            continue;
        }
        if (id == OP(SETUP_EXCEPT) || id == OP(SETUP_LOOP))
        {
            /* 3.6/3.7: a loop's exit (its break target) restores the level. */
            if (jt(c, p) >= count) return walk_refuse(w, pc, "block setup has no exact level or handler");
            uint32_t entry = id == OP(SETUP_LOOP) ? stack : push_block(w, stack, K66_HANDLER, (uint32_t)depth);
            uint32_t body = push_block(w, stack, id == OP(SETUP_LOOP) ? K66_LOOP : K66_SETUP, (uint32_t)depth);
            if (body < w->capacity) w->blocks[body].origin = pc;
            if (!enter(w, pc, jt(c, p), depth + taken.net, entry)
                || !enter(w, pc, pc + 1, depth + fall.net, body)) return K66_REFUSED;
            continue;
        }
        if (id == OP(BREAK_LOOP) || id == OP(CONTINUE_LOOP))
        {
            /* K74: the interpreter unwinds every block above the innermost
             * loop block (an except-handler block down to its saved exception,
             * any other block to its level). CONTINUE_LOOP then jumps with the
             * loop block open, which the compiler emits only across at least
             * one such block; BREAK_LOOP pops the loop block to its level and
             * continues at the SETUP_LOOP target. */
            uint32_t at = stack, crossed = 0;
            int64_t left = depth;
            bool outside = false; /* a local walk does not know the frame around its handler */
            while (at != PY_NO_INDEX && w->blocks[at].kind != K66_LOOP)
            {
                const k66_block *b = w->blocks + at;
                if (left < (int64_t)b->level + (b->kind == K66_HANDLER ? 3 : 0))
                {
                    if (!local) return walk_refuse(w, pc, "loop exit unwinds a block below its level");
                    outside = true;
                    break;
                }
                left = b->level;
                at = b->parent;
                ++crossed;
            }
            /* The exit leaves the local walk: this path ends, as it did
             * before the walk followed loop exits. Every queued path is still
             * checked. */
            if (outside || (local && at == PY_NO_INDEX)) continue;
            if (at == PY_NO_INDEX) return walk_refuse(w, pc, "BREAK_LOOP/CONTINUE_LOOP has no loop block to unwind to");
            const k66_block *loop = w->blocks + at;
            if (id == OP(CONTINUE_LOOP))
            {
                if (!crossed || jt(c, p) >= count || jt(c, p) <= loop->origin || jt(c, p) >= pc)
                    return walk_refuse(w, pc, "CONTINUE_LOOP does not leave a protected block for its own loop header");
                if (!enter(w, pc, jt(c, p), left, at)) return K66_REFUSED;
                continue;
            }
            if (left < (int64_t)loop->level || loop->origin >= count || jt(c, ops + loop->origin) >= count)
                return walk_refuse(w, pc, "BREAK_LOOP unwinds its loop block below its level");
            if (!enter(w, pc, jt(c, ops + loop->origin), loop->level, loop->parent)) return K66_REFUSED;
            continue;
        }
        if (id == OP(POP_BLOCK))
        {
            if (local && !top) return K66_UNKNOWN;
            if (!top || (top->kind != K66_SETUP && top->kind != K66_LOOP)) return walk_refuse(w, pc, "POP_BLOCK does not close a setup block");
            if (depth != top->level && (legacy || depth != (int64_t)top->level + 1))
                return walk_refuse(w, pc, "POP_BLOCK closes a block at a value depth the compiler never leaves");
            /* 3.8+ never keeps a constant return value across unwinding. */
            if (depth != top->level && pc && !label[pc] && ops[pc - 1].raw.id == OP(LOAD_CONST) && w->depth[pc - 1] >= 0
                && w->depth[pc - 1] + 1 == depth && same_stack(w, w->stack[pc - 1], stack))
                return walk_refuse(w, pc, "constant is kept across POP_BLOCK; the compiler loads a returned constant after unwinding");
            /* A value kept above the level is a saved return value; it is
             * never discarded or carried along a jump. */
            if (depth != top->level && pc + 1 < count && !py_k92_k66_saved(c, pc) /* K92 */
                && (ops[pc + 1].raw.id == OP(POP_TOP) || ops[pc + 1].raw.id == OP(POP_EXCEPT) || unconditional(ops + pc + 1)))
                return walk_refuse(w, pc, "POP_BLOCK keeps a value above its level that is not a saved return value");
            if (!enter(w, pc, pc + 1, depth, top->parent)) return K66_REFUSED;
            continue;
        }
        if (id == OP(POP_EXCEPT) || id == OP(END_ASYNC_FOR))
        {
            if (local && !top) return K66_UNKNOWN;
            if (!top || top->kind != K66_HANDLER) return walk_refuse(w, pc, "handler exit does not close an exception-handler block");
            int64_t expected = (int64_t)top->level + (id == OP(END_ASYNC_FOR) ? 6 : 3);
            bool saved = !legacy && id == OP(POP_EXCEPT) && depth == expected + 1 && pc && (ops[pc - 1].raw.id == OP(ROT_FOUR)
                || (pc > 1 && py_k92_k66_saved(c, pc - 1))); /* K92 */
            if (depth != expected && !saved)
                return walk_refuse(w, pc, "handler exit does not find the saved exception directly above its level");
            if (local && top->parent == PY_NO_INDEX) continue; /* the root handler is closed */
            if (!enter(w, pc, pc + 1, depth + fall.net, top->parent)) return K66_REFUSED;
            continue;
        }
        if (id == OP(RETURN_VALUE))
        {
            /* 3.6/3.7 let the return unwind loop and except blocks. */
            if (top && !legacy) return walk_refuse(w, pc, "return leaves a frame block open; the compiler unwinds every block first");
            continue;
        }
        if (id == OP(RAISE_VARARGS) || id == OP(RERAISE)) continue;
        if (id == OP(END_FINALLY))
        {
            /* 3.6-3.8 except dispatch end: re-raise with the handler state. */
            if (!top || top->kind != K66_HANDLER || depth != (int64_t)top->level + 6)
                return local ? K66_UNKNOWN : walk_refuse(w, pc, "END_FINALLY does not end an except dispatch at its handler state");
            continue;
        }
        if (branch(c, p))
        {
            if (jt(c, p) >= count) return K66_UNKNOWN;
            if (!enter(w, pc, jt(c, p), depth + taken.net, stack)) return K66_REFUSED;
            if (unconditional(p)) continue;
        }
        if (!enter(w, pc, pc + 1, depth + fall.net, stack)) return K66_REFUSED;
    }
    return K66_OK;
}
static bool blocks39(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    size_t count = c->norm.count;
    if (!count || count > PY_MAX_OPS) return true;
    bool legacy = c->view.mode < XXBYTE_PYTHON_MODE(3, 8), shared = false;
    k66_walk w = { s, c, NULL, NULL, NULL, 0, NULL, 0, 0, NULL, 0 };
    w.capacity = (uint32_t)count * 2u + 2u;
    w.depth = xdc_arena_alloc(&s->arena, count * sizeof(*w.depth));
    w.stack = xdc_arena_alloc(&s->arena, count * sizeof(*w.stack));
    w.queue = xdc_arena_alloc(&s->arena, count * sizeof(*w.queue));
    w.blocks = xdc_arena_alloc(&s->arena, (size_t)w.capacity * sizeof(*w.blocks));
    uint8_t *label = xdc_arena_alloc(&s->arena, count);
    if (!w.depth || !w.stack || !w.queue || !w.blocks || !label) return limit(c);
    memset(label, 0, count);
    for (size_t i = 0; i < count; i++)
    {
        if (!tick(s)) return limit(c);
        w.depth[i] = -1;
        if (branch(c, ops + i) && jt(c, ops + i) < count) label[jt(c, ops + i)] = 1;
        /* 3.8 shares a finally body between a NULL marker and an exception
         * state; 3.6/3.7 unwind finally and with blocks dynamically at
         * END_FINALLY. Such code gets only local except-handler walks. */
        uint32_t id = ops[i].raw.id;
        if ((c->view.mode == XXBYTE_PYTHON_MODE(3, 8)
                && (id == OP(BEGIN_FINALLY) || id == OP(CALL_FINALLY) || id == OP(POP_FINALLY)
                    || id == OP(WITH_CLEANUP_START) || id == OP(WITH_CLEANUP_FINISH)))
            || (legacy && (id == OP(SETUP_FINALLY) || id == OP(SETUP_WITH) || id == OP(SETUP_ASYNC_WITH)
                || id == OP(WITH_CLEANUP_START) || id == OP(WITH_CLEANUP_FINISH)))) shared = true;
    }
    if (!shared)
    {
        uint32_t flags = c->view.metadata.flags;
        int64_t first = c->view.mode == XXBYTE_PYTHON_MODE(3, 10) && (flags & (0x20u | 0x80u | 0x200u)) ? 1 : 0;
        if (!enter(&w, 0, 0, first, PY_NO_INDEX)) return false;
        return run(&w, label, legacy, false) != K66_REFUSED;
    }
    /* Local walks: each except handler from its entry state, relative to its
     * own level. Instructions visited by one walk are reset for the next. */
    w.touched = xdc_arena_alloc(&s->arena, count * sizeof(*w.touched));
    if (!w.touched) return limit(c);
    for (uint32_t root = 0; root < count; root++)
    {
        if (!tick(s)) return limit(c);
        uint32_t id = ops[root].raw.id;
        if (!(id == OP(SETUP_EXCEPT) || (!legacy && id == OP(SETUP_FINALLY))) || jt(c, ops + root) >= count) continue;
        w.used = 0; w.queued = 0; w.marked = 0;
        if (!enter(&w, root, jt(c, ops + root), 6, push_block(&w, PY_NO_INDEX, K66_HANDLER, 0))) return false;
        if (run(&w, label, legacy, true) == K66_REFUSED) return false;
        for (uint32_t i = 0; i < w.marked; i++)
            w.depth[w.touched[i]] = -1;
    }
    return true;
}
/* ---- 3.6-3.9 peephole jump threading ---------------------------------
 * The peephole pass retargets every jump to an unconditional jump at the
 * final target and spells a threaded JUMP_FORWARD as JUMP_ABSOLUTE. A
 * forward JUMP_ABSOLUTE is therefore a break or a threaded jump. Reachable
 * instructions only: dead code keeps whatever its producer left. */
static bool reachable_legacy(py_source *s, const py_code *c, uint8_t *seen, uint32_t *queue)
{
    const py_op *ops = c->norm.ops;
    size_t count = c->norm.count;
    uint32_t queued = 0;
    memset(seen, 0, count);
    seen[0] = 1; queue[queued++] = 0;
    while (queued)
    {
        if (!tick(s)) return false;
        uint32_t pc = queue[--queued];
        const py_op *p = ops + pc;
        uint32_t next[2] = { PY_NO_INDEX, PY_NO_INDEX };
        uint32_t id = p->raw.id;
        if (branch(c, p) && jt(c, p) < count) next[0] = jt(c, p);
        if (!unconditional(p) && !terminal(p) && id != OP(BREAK_LOOP) && id != OP(CONTINUE_LOOP) && pc + 1 < count) next[1] = pc + 1;
        for (unsigned k = 0; k < 2; k++)
            if (next[k] != PY_NO_INDEX && !seen[next[k]])
            {
                seen[next[k]] = 1;
                queue[queued++] = next[k];
            }
    }
    return true;
}
static bool threaded(const py_code *c, uint32_t pc, uint32_t target, uint32_t final)
{
    const py_op *ops = c->norm.ops;
    for (uint32_t j = pc + 1; j < c->norm.count; j++)
        if (j != target && unconditional(ops + j) && (jt(c, ops + j) == target || jt(c, ops + j) == final)) return true;
    return false;
}
static bool witness(const py_code *c, uint32_t pc, uint32_t target)
{
    const py_op *ops = c->norm.ops;
    /* A forward jump was threaded through a jump behind it. */
    for (uint32_t j = pc + 1; j < c->norm.count; j++)
        if (unconditional(ops + j) && jt(c, ops + j) == target) return true;
    return false;
}
/* The peephole pass threads a jump only when the final absolute byte
 * offset fits the instruction's existing EXTENDED_ARG prefixes. */
static bool threadable(const py_code *c, const py_op *p, uint32_t final)
{
    if (final >= c->norm.count) return false;
    uint32_t offset = c->norm.ops[final].offset, units = 1;
    while (units < 4 && (offset >> (8 * units))) ++units;
    return units * 2 <= p->raw.size;
}
static bool legacy_jumps(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    size_t count = c->norm.count;
    if (!count || count > PY_MAX_OPS) return true;
    uint8_t *seen = xdc_arena_alloc(&s->arena, count), *handler = xdc_arena_alloc(&s->arena, count);
    uint32_t *queue = xdc_arena_alloc(&s->arena, count * sizeof(*queue));
    if (!seen || !handler || !queue) return limit(c);
    memset(handler, 0, count);
    for (uint32_t pc = 0; pc < count; pc++)
    {
        if (!tick(s)) return limit(c);
        if (branch(c, ops + pc) && jt(c, ops + pc) >= count) return true; /* other admission owns malformed targets */
        if ((ops[pc].flags & PY_SETUP) && jt(c, ops + pc) < count) handler[jt(c, ops + pc)] = 1;
        if (branch(c, ops + pc)) handler[jt(c, ops + pc)] |= 2;
        if (ops[pc].raw.id == OP(NOP))
        {
            py_reason(c->result, ops + pc, "3.6-3.9 code keeps a NOP; the peephole pass removes every NOP");
            return false;
        }
    }
    if (!reachable_legacy(s, c, seen, queue)) return limit(c);
    bool modern = c->view.mode >= XXBYTE_PYTHON_MODE(3, 8);
    for (uint32_t pc = 0; pc < count; pc++)
    {
        uint32_t raw = ops[pc].raw.id;
        if (!seen[pc] || !branch(c, ops + pc) || (ops[pc].flags & PY_SETUP) || raw == OP(SETUP_LOOP) || raw == OP(SETUP_EXCEPT)
            || raw == OP(SETUP_FINALLY) || raw == OP(SETUP_WITH) || raw == OP(SETUP_ASYNC_WITH)) continue;
        if (!tick(s)) return limit(c);
        const py_op *p = ops + pc;
        uint32_t target = jt(c, p);
        bool forward_absolute = p->raw.id == OP(JUMP_ABSOLUTE) && target > pc;
        if (forward_absolute)
        {
            /* threaded() scans the code behind the jump. */
            if ((uint64_t)s->work < count) return limit(c);
            s->work -= count;
        }
        if (forward_absolute && unconditional(ops + target) && threadable(c, p, jt(c, ops + target))
            && !threaded(c, pc, target, jt(c, ops + target)))
        {
            py_reason(c->result, p, "forward jump to an unconditional jump is neither a break nor a threaded jump");
            return false;
        }
        /* 3.6/3.7 loop exits put a label on the loop's POP_BLOCK; the jump
         * behind it belongs to the enclosing statement and may stay unthreaded. */
        if (target && unconditional(ops + target) && threadable(c, p, jt(c, ops + target))
            && (ops[target - 1].raw.id == OP(POP_EXCEPT)
                || (ops[target - 1].raw.id == OP(POP_BLOCK) && (modern || !(handler[target - 1] & 2)))))
        {
            py_reason(c->result, p, "jump enters the exit jump of a protected block; the peephole pass threads it");
            return false;
        }
        /* 3.6/3.7 spell break BREAK_LOOP: a forward JUMP_ABSOLUTE is threaded
         * through a later jump that still targets the same instruction. */
        if (!modern && forward_absolute && !unconditional(ops + target) && !witness(c, pc, target))
        {
            py_reason(c->result, p, "3.6/3.7 forward JUMP_ABSOLUTE has no threaded jump to the same target");
            return false;
        }
        if (!modern) continue;
        /* An unthreaded forward JUMP_ABSOLUTE behind an unwind is a break;
         * the compiler keeps the dead suite exit after it. */
        if (forward_absolute && protected_exit(s, c, pc) && !threaded(c, pc, target, target)
            && (pc + 1 >= count || (handler[pc + 1] & 1) || ops[pc + 1].raw.id == OP(RERAISE) || ops[pc + 1].raw.id == OP(END_FINALLY)))
        {
            py_reason(c->result, p, "protected exit jump spelled as a break lacks the compiler's dead suite exit");
            return false;
        }
    }
    return true;
}
bool py_k66_input(py_source *s, const py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 10)) return true;
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 9) && !legacy_jumps(s, c)) return false;
    if (!blocks39(s, c)) return false;
    return c->view.mode != XXBYTE_PYTHON_MODE(3, 10) || exits310(s, c);
}
bool py_k66_with_return_marker(py_source *s, const py_code *c, uint32_t first, uint32_t finish)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 10)) return true;
    const py_op *ops = c->norm.ops;
    if (finish >= c->norm.count || c->norm.count - finish < 2 || ops[finish].raw.id != OP(LOAD_CONST)
        || ops[finish + 1].raw.id != OP(RETURN_VALUE) || none_at(s, c, finish)) return true;
    if (first > c->norm.count) return true;
    if (first && ops[first - 1].raw.id == OP(NOP)) return true;
    /* The marker may also be absorbed by the line of an inner unwind the
     * statement falls out of; then the exit is entered by fall-through. */
    bool entered = !first || (ops[first - 1].flags & PY_STOP) || unconditional(ops + first - 1);
    for (uint32_t pc = 0; pc < c->norm.count && !entered; pc++)
    {
        if (!tick(s)) return limit(c);
        if (jt(c, ops + pc) == first) entered = true;
    }
    if (!entered) return true;
    py_reason(c->result, first < c->norm.count ? ops + first : NULL,
        "context-manager exit returns a constant without the return statement's line marker");
    return false;
}
