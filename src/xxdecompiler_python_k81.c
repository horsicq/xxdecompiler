/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k81.h"
#include "xxdecompiler_python_compose.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_k69.h"
#include "xxdecompiler_python_legacy_epilogues.h"
#include "xxdecompiler_python_legacy_history.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define K81_SPAN 16384u
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool legacy(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(7) && !py_legacy_cleanup_erased(&c->norm)
        && c->exception_count && !c->genexpr;
}
static bool jump(const py_op *p)
{
    return (p->flags & (PY_JUMP | PY_COND | PY_SETUP | PY_GEN_SKIP)) == PY_JUMP
        && (p->raw.id == OP(JUMP_FORWARD) || p->raw.id == OP(JUMP_ABSOLUTE));
}
static bool none(py_source *s, const py_code *c, uint32_t pc)
{
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    return pc < c->norm.count && c->norm.ops[pc].raw.id == OP(LOAD_CONST)
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], c->norm.ops[pc].arg, &o) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, o, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}
/* No reachable operation of [first, end) falls through to `end`, jumps out
 * of the range or names `end`: every path that enters at `first` ends in
 * RETURN_VALUE or RAISE_VARARGS. Handlers and cleanups of statements inside
 * are entered through their setup targets. BREAK_LOOP and CONTINUE_LOOP
 * leave the range through the block stack and are refused. */
static bool replay(py_source *s, const py_code *c, uint32_t first, uint32_t end, bool lax)
{
    /* Every path from `first` ends in a return, a raise or the re-raising
     * END_FINALLY of a dispatch inside, and stays in (first, end). The block
     * depth relative to the entry is replayed: no POP_BLOCK or POP_EXCEPT
     * closes a block the range did not open, and every merge agrees. With
     * `lax` only the block closes are checked: a path that leaves the range
     * or ends another way is not followed. */
    const py_op *ops = c->norm.ops;
    if (first >= end || end > c->norm.count || end - first > K81_SPAN) return false;
    uint32_t count = end - first, depth = 0, late = 0;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *stack = (uint32_t *)xdc_arena_alloc(&s->arena, (size_t)count * sizeof(*stack));
    uint32_t *pending = (uint32_t *)xdc_arena_alloc(&s->arena, (size_t)count * sizeof(*pending));
    if (!seen || !stack || !pending) return false;
    memset(seen, 0, count);
    seen[0] = 1; /* block depth + 1; 0 is unseen */
    stack[depth++] = first;
    for (;;)
    {
        if (!depth)
        {
            /* A shared suite no normal path entered is entered by its
             * exception edge, at the depth of its SETUP instruction. */
            bool more = false;
            while (late && !more)
            {
                uint32_t setup = pending[--late], target = ops[setup].target;
                if (seen[target - first]) continue;
                seen[target - first] = seen[setup - first];
                stack[depth++] = target;
                more = true;
            }
            if (!more) break;
        }
        uint32_t pc = stack[--depth];
        for (;;)
        {
            const py_op *p = ops + pc;
            uint32_t next = PY_NO_INDEX, level = seen[pc - first], out = level;
            if (!tick(s)) return false;
            if (p->raw.id == OP(BREAK_LOOP) || p->raw.id == OP(CONTINUE_LOOP) || (p->flags & PY_GEN_SKIP))
            {
                if (!lax) return false;
                break;
            }
            if (p->raw.id == OP(POP_BLOCK) || p->raw.id == OP(POP_EXCEPT))
            {
                if (level < 2) return false;
                out = level - 1;
            }
            if (p->raw.id == OP(CALL_FINALLY))
            {
                /* 3.8: the finally suite runs and control returns behind the call. */
                bool inside = p->target > first && p->target < end;
                if (!inside && !lax) return false;
                if (inside && !seen[p->target - first]) { seen[p->target - first] = (uint8_t)level; stack[depth++] = p->target; }
                next = pc + 1;
            }
            else if (p->raw.id == OP(SETUP_LOOP))
            {
                /* The loop block; its target follows the loop's POP_BLOCK. */
                if (level >= 64) return false;
                bool inside = p->target > first && p->target < end;
                if (!inside && !lax) return false;
                if (inside && !seen[p->target - first]) { seen[p->target - first] = (uint8_t)level; stack[depth++] = p->target; }
                else if (inside && seen[p->target - first] != level && !lax) return false;
                out = level + 1;
                next = pc + 1;
            }
            else if (p->flags & (PY_JUMP | PY_SETUP))
            {
                bool inside = p->target > first && p->target < end;
                if (!inside && !lax) return false;
                uint32_t at = level;
                if (p->flags & PY_SETUP)
                {
                    if (level >= 64) return false;
                    out = level + 1;
                    at = p->raw.id == OP(SETUP_EXCEPT) ? level + 1 : level;
                }
                if (!inside) {}
                else if (p->raw.id == OP(SETUP_FINALLY) || p->raw.id == OP(SETUP_WITH) || p->raw.id == OP(SETUP_ASYNC_WITH))
                    pending[late++] = pc;
                else if (!seen[p->target - first]) { seen[p->target - first] = (uint8_t)at; stack[depth++] = p->target; }
                else if (seen[p->target - first] != at && !lax) return false;
                if ((p->flags & (PY_COND | PY_SETUP)) || p->raw.id == OP(FOR_ITER)) next = pc + 1;
            }
            else if (p->raw.id == OP(RETURN_VALUE) || p->raw.id == OP(RAISE_VARARGS)) {}
            else if (p->flags & PY_STOP)
            {
                /* The re-raising END_FINALLY of a dispatch inside; any other
                 * stop has no proven role here. */
                if (p->raw.id != OP(END_FINALLY) && !lax) return false;
            }
            else next = pc + 1;
            if (next == PY_NO_INDEX) break;
            if (next >= end)
            {
                if (!lax) return false;
                break;
            }
            if (seen[next - first])
            {
                if (seen[next - first] != out && !lax) return false;
                break;
            }
            seen[next - first] = (uint8_t)out;
            pc = next;
        }
    }
    return true;
}
static bool terminal(py_source *s, const py_code *c, uint32_t first, uint32_t end)
{
    return replay(s, c, first, end, false);
}
bool py_k81_binding(py_source *s, const py_code *c, uint32_t setup, uint32_t bound, const py_expr *name, uint32_t *pop)
{
    *pop = PY_NO_INDEX;
    if (!legacy(c) || !name || bound >= c->norm.count || setup + 2 >= bound) return false;
    const py_legacy_cleanup *r = py_legacy_cleanup_setup(&c->norm, setup);
    const py_op *ops = c->norm.ops;
    bool old = c->view.mode == PY(6);
    if (!r || !r->binding || r->terminal || r->with || r->first != setup || r->unwind_slots != (old ? 3u : 0u)
        || ops[setup].raw.id != OP(SETUP_FINALLY) || ops[setup].target != r->dispatch
        || r->dispatch + 3 != r->end || ops[r->end].raw.id != OP(END_FINALLY) || ops[r->end].raw_arg
        || ops[r->dispatch + 1].raw_arg != name->arg || !none(s, c, r->dispatch)
        || r->end + (old ? 2u : 3u) != bound || !jump(ops + bound - 1)
        || ops[bound - 1].target >= c->norm.count || ops[bound - 1].target == bound - 1) return false;
    uint32_t dead = PY_NO_INDEX;
    if (r->body_end == r->dispatch)
    {
        /* The pass deletes unreachable instructions only behind a return. */
        if (ops[r->dispatch - 1].raw.id != OP(RETURN_VALUE)) return false;
    }
    else if (old)
    {
        if (r->body_end + 3 != r->dispatch || ops[r->body_end].raw.id != OP(POP_BLOCK)
            || ops[r->body_end + 1].raw.id != OP(POP_EXCEPT) || !none(s, c, r->body_end + 2)
            || ops[r->body_end - 1].raw.id != OP(RAISE_VARARGS)) return false;
        dead = r->body_end + 1;
    }
    else
    {
        if (r->body_end + 2 != r->dispatch || ops[r->body_end].raw.id != OP(POP_BLOCK)
            || !none(s, c, r->body_end + 1) || ops[r->body_end - 1].raw.id != OP(RAISE_VARARGS)) return false;
    }
    if (!old)
    {
        if (ops[r->end + 1].raw.id != OP(POP_EXCEPT)) return false;
        dead = r->end + 1;
    }
    if (!terminal(s, c, setup + 1, r->body_end)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        const py_op *p = ops + pc;
        if (!(p->flags & (PY_SETUP | PY_JUMP)) && p->raw.id != OP(SETUP_LOOP)) continue;
        if (pc >= setup && pc < bound) continue;
        if (p->target > setup && p->target < bound) return false;
    }
    *pop = dead;
    return true;
}
/* The handler whose name cleanup is `b` and whose exit jump is `pc` is one
 * py_k81_binding admits: the release's layout behind a suite that ends in
 * return or raise, and no path of the suite completes. A K69 handler whose
 * last statement is `if t: raise` has the same layout but completes. */
static bool admitted(py_source *s, const py_code *c, const py_legacy_cleanup *b, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    if (!b->binding || b->body_end > b->dispatch || b->body_end <= b->first + 1
        || b->end + (c->view.mode == PY(6) ? 1u : 2u) != pc) return false;
    if (b->body_end == b->dispatch ? ops[b->dispatch - 1].raw.id != OP(RETURN_VALUE)
        : ops[b->body_end - 1].raw.id != OP(RAISE_VARARGS)) return false;
    return terminal(s, c, b->first + 1, b->body_end);
}
bool py_k81_handler_exit(py_source *s, const py_code *c, uint32_t header, uint32_t pc)
{
    if (!legacy(c) || header >= c->norm.count || pc >= c->norm.count || pc <= header) return false;
    const py_op *ops = c->norm.ops;
    uint32_t exit = ops[header].target;
    if (ops[header].raw.id != OP(FOR_ITER) || exit <= pc || exit >= c->norm.count || !jump(ops + pc)
        || ops[exit].raw.id != OP(POP_BLOCK)) return false;
    /* The loop's own block: SETUP_LOOP names the instruction behind the POP_BLOCK that FOR_ITER names. */
    bool block = false;
    for (uint32_t j = 0; j < header && !block; ++j)
    {
        if (!tick(s)) return false;
        block = ops[j].raw.id == OP(SETUP_LOOP) && ops[j].target == exit + 1;
    }
    if (!block) return false;
    unsigned regions = 0;
    for (const py_try_region *r = c->tries; r; r = r->next)
    {
        if (!tick(s) || ++regions > 256) return false;
        if (r->first <= header || r->after > exit || pc < r->dispatch || pc >= r->after) continue;
        unsigned handlers = 0;
        for (const exception_handler *h = r->handlers; h; h = h->following)
        {
            if (!tick(s) || ++handlers > 64) return false;
            if (!h->name || h->tail != pc || h->end != pc + 1 || h->first >= pc) continue;
            /* Only the spelling py_k81_binding admitted: the exit follows the
             * END_FINALLY of the name cleanup (3.6) or its dead POP_EXCEPT (3.7). */
            const py_legacy_cleanup *b = py_legacy_cleanup_setup(&c->norm, h->first - 1);
            /* The unreachable exit still names this loop: its header (the
             * threaded spelling) or an instruction of the body behind it. */
            return b && admitted(s, c, b, pc)
                && (ops[pc].target == header || (ops[pc].target > pc && ops[pc].target < exit));
        }
    }
    return false;
}
/* The dead jump at the statement end (`r->after`) and the exit target
 * `target` of the body and the handlers are one of the two spellings the
 * peephole pass leaves when the statement end was an unconditional jump at
 * pass time:
 *   the label is a raw JUMP_FORWARD to `target` (K69's form), or
 *   the label is a raw JUMP_ABSOLUTE to an earlier instruction and `target`
 *   is a later raw JUMP_ABSOLUTE to the same instruction: the label was a
 *   JUMP_FORWARD to that later jump (the loop latch) when the exits in front
 *   of it were threaded, and was threaded itself afterwards. */
static bool label_form(const py_code *c, const py_try_region *r, uint32_t target)
{
    const py_op *ops = c->norm.ops, *label = ops + r->after;
    if (label->raw.id == OP(JUMP_FORWARD)) return label->target == target && (label->flags & PY_LEGACY_DEAD);
    const py_op *far = ops + target;
    return label->raw.id == OP(JUMP_ABSOLUTE) && label->target < r->first && jump(far)
        && far->raw.id == OP(JUMP_ABSOLUTE) && far->target == label->target;
}
bool py_k81_same_label(const py_code *c, const py_try_region *r, uint32_t target, uint32_t join)
{
    /* Only next to the body exit py_k81_label proved: the absolute jump in
     * front of the handlers names the same target. */
    return legacy(c) && join == r->after && join < c->norm.count && target > join && target < c->norm.count
        && r->dispatch && jump(c->norm.ops + r->dispatch - 1) && c->norm.ops[r->dispatch - 1].raw.id == OP(JUMP_ABSOLUTE)
        && c->norm.ops[r->dispatch - 1].target == target
        && jump(c->norm.ops + join) && c->norm.ops[join].raw.id == OP(JUMP_ABSOLUTE) && label_form(c, r, target);
}
uint32_t py_k81_label(py_source *s, const py_code *c, const py_try_region *r, uint32_t normal_end)
{
    if (!legacy(c) || !normal_end || normal_end > c->norm.count || r->after >= c->norm.count
        || r->after <= r->dispatch || r->cleanup + 1 != r->after
        || c->norm.ops[r->cleanup].raw.id != OP(END_FINALLY)) return PY_NO_INDEX;
    const py_op *ops = c->norm.ops, *p = ops + normal_end - 1, *label = ops + r->after;
    if (p->raw.id != OP(JUMP_ABSOLUTE) || !jump(p) || p->target <= r->after || p->target >= c->norm.count
        || !jump(label)) return PY_NO_INDEX;
    if (!label_form(c, r, p->target)) return PY_NO_INDEX;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        if (!tick(s) || ++clauses > 63 || h->bare || h->end <= h->first || h->end > r->cleanup) return PY_NO_INDEX;
        if (h->name)
        {
            uint32_t pop;
            /* The binding spellings of K69 (the suite completes) and K81 (it
             * does not); both keep the exit jump as the last operation. */
            if (h->tail >= h->end || h->tail + 1 != h->end || !h->first
                || ops[h->tail].raw.id != OP(JUMP_ABSOLUTE) || !jump(ops + h->tail)
                || ops[h->tail].target != p->target
                || (!py_k69_binding(s, c, h->first - 1, h->end, h->name)
                    && !py_k81_binding(s, c, h->first - 1, h->end, h->name, &pop))) return PY_NO_INDEX;
            continue;
        }
        if (h->pop == PY_NO_INDEX && h->tail == PY_NO_INDEX)
        {
            /* No restored exit at all: the pass removed it behind a return. */
            if (ops[h->end - 1].raw.id != OP(RETURN_VALUE) || !terminal(s, c, h->first, h->end)) return PY_NO_INDEX;
            continue;
        }
        if (h->pop >= h->end || h->tail >= h->end || h->pop + 2 != h->end || h->tail + 1 != h->end
            || ops[h->pop].raw.id != OP(POP_EXCEPT)
            || ops[h->tail].raw.id != OP(JUMP_ABSOLUTE) || !jump(ops + h->tail)
            || ops[h->tail].target != p->target) return PY_NO_INDEX;
        if (ops[h->pop].restore_target != r->dispatch
            && (ops[h->pop].restore_target != PY_NO_INDEX || h->pop <= h->first
                || ops[h->pop - 1].raw.id != OP(RAISE_VARARGS) || !terminal(s, c, h->first, h->pop))) return PY_NO_INDEX;
    }
    if (!clauses) return PY_NO_INDEX;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return PY_NO_INDEX;
        const py_op *q = ops + pc;
        if (!(q->flags & (PY_JUMP | PY_SETUP)) && q->raw.id != OP(SETUP_LOOP)) continue;
        if (pc < r->first || pc >= r->after)
        {
            if (q->target >= r->dispatch && q->target <= r->after) return PY_NO_INDEX;
        }
        else if (q->target == r->after) return PY_NO_INDEX; /* the label is dead */
    }
    return r->after;
}
/* The exit of one handler: 0 when no path of its suite completes (it has
 * no exit), 1 with the exit jump in `*exit`, -1 for any other spelling. */
static int handler_exit(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h, uint32_t *exit)
{
    const py_op *ops = c->norm.ops;
    if (h->first >= h->end || h->end > r->after || h->end > c->norm.count) return -1;
    if (h->name)
    {
        uint32_t pop;
        if (h->bare || h->tail >= h->end || h->tail + 1 != h->end || !h->first || !jump(ops + h->tail)
            || (!py_k69_binding(s, c, h->first - 1, h->end, h->name)
                && !py_k81_binding(s, c, h->first - 1, h->end, h->name, &pop))) return -1;
        *exit = h->tail;
        return 1;
    }
    if (h->bare)
    {
        uint32_t stop = py_legacy_bare_suite_end(c, h);
        if (h->following || stop <= h->first || stop > h->end || h->end - stop > 1
            || h->tail == PY_NO_INDEX || h->tail <= h->first || h->tail + 1 != stop || h->pop + 1 != h->tail
            || ops[h->pop].raw.id != OP(POP_EXCEPT) || ops[h->pop].restore_target != r->dispatch
            || !jump(ops + h->tail)) return -1;
        *exit = h->tail;
        return 1;
    }
    if (h->pop == PY_NO_INDEX && h->tail == PY_NO_INDEX)
        return ops[h->end - 1].raw.id == OP(RETURN_VALUE) && terminal(s, c, h->first, h->end) ? 0 : -1;
    if (h->pop >= h->end || h->tail != h->pop + 1 || h->tail + 1 != h->end || ops[h->pop].raw.id != OP(POP_EXCEPT)
        || !jump(ops + h->tail)) return -1;
    if (ops[h->pop].restore_target != r->dispatch
        && (ops[h->pop].restore_target != PY_NO_INDEX || h->pop <= h->first
            || ops[h->pop - 1].raw.id != OP(RAISE_VARARGS) || !terminal(s, c, h->first, h->pop))) return -1;
    *exit = h->tail;
    return 1;
}
uint32_t py_k81_else(py_source *s, const py_code *c, const py_try_region *r, uint32_t first, uint32_t end)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < PY(6) || c->view.mode > PY(8) || py_legacy_cleanup_erased(&c->norm) || c->genexpr
        || !r->handlers || first != r->after || first >= end || end > c->norm.count
        || !r->dispatch || r->dispatch >= first
        || ops[r->dispatch - 1].raw.id != OP(JUMP_FORWARD) || !jump(ops + r->dispatch - 1)
        || ops[r->dispatch - 1].target != first) return 0;
    uint32_t join = 0;
    unsigned clauses = 0;
    for (const exception_handler *h = r->handlers; h; h = h->following)
    {
        uint32_t exit = 0;
        if (!tick(s) || ++clauses > 63) return 0;
        int kind = handler_exit(s, c, r, h, &exit);
        if (kind < 0) return 0;
        if (!kind) continue;
        /* The exit that skips the else suite is the handler's own
         * JUMP_FORWARD; an absolute spelling is threading history. */
        if (ops[exit].raw.id != OP(JUMP_FORWARD) || ops[exit].target <= first || ops[exit].target > end
            || (join && join != ops[exit].target)) return 0;
        join = ops[exit].target;
    }
    if (!join) return 0;
    for (size_t i = 0; i < c->exception_count; ++i)
    {
        if (!tick(s)) return 0;
        const py_exception *e = c->exceptions + i;
        if (e->target >= first && e->target < join)
        {
            if (e->first < first || e->end > join) return 0;
        }
        else if (e->first < join && e->end > first)
        {
            /* Not a statement of the suite: the block of an enclosing
             * statement, whose handler lies behind the suite. A handler in
             * front of it (this dispatch) would make the suite protected. */
            if (e->target < join) return 0;
        }
    }
    for (const py_legacy_cleanup *k = py_legacy_cleanup_regions(&c->norm); k; k = k->next)
    {
        if (!tick(s)) return 0;
        bool a = k->first >= first && k->first < join, b = k->end >= first && k->end < join;
        if (a != b) return 0;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return 0;
        const py_op *p = ops + pc;
        if (!(p->flags & (PY_JUMP | PY_SETUP)) && p->raw.id != OP(SETUP_LOOP)) continue; /* SETUP_LOOP carries no flag */
        bool inside = pc >= first && pc < join;
        if (inside && (p->flags & (PY_JUMP | PY_COND)) == PY_JUMP
            && p->target > pc && p->raw.id == OP(JUMP_ABSOLUTE)) return 0;
        if (!inside && p->target >= first && p->target < join
            && !(pc + 1 == r->dispatch && p->raw.id == OP(JUMP_FORWARD) && p->target == first)) return 0;
        if (inside && (p->target < first || p->target > join)) return 0;
    }
    return join;
}
/* `at` is the unconditional jump the exit `target` was threaded through:
 * it names `target`, or it was threaded once more afterwards and `target`
 * is an unconditional jump to the instruction `at` names now. */
static bool witness(const py_op *ops, uint32_t at, uint32_t target)
{
    return jump(ops + at) && (ops[at].target == target
        || (at != target && jump(ops + target) && ops[target].target == ops[at].target));
}
/* The widest absolute address the instruction can hold, its EXTENDED_ARG
 * prefixes included. */
static uint32_t room(const py_op *p)
{
    return p->raw.size >= 8 ? 0xffffffffu : p->raw.size >= 6 ? 0xffffffu : p->raw.size >= 4 ? 0xffffu : 0xffu;
}
/* The JUMP_FORWARD at `pc` names an unconditional jump although the absolute
 * address of that jump's target fits it: the pass threads such a jump. */
static bool unthreaded(const py_code *c, uint32_t pc)
{
    const py_op *ops = c->norm.ops;
    uint32_t target = ops[pc].target;
    return jump(ops + pc) && ops[pc].raw.id == OP(JUMP_FORWARD) && target < c->norm.count && jump(ops + target)
        && ops[target].target < c->norm.count && ops[ops[target].target].offset <= room(ops + pc);
}
#define K81_EXIT "legacy try normal exit is not the compiler's jump spelling"
#define K81_PLAIN "legacy handler closes a block it did not open"
#define K81_WORK "legacy handler block replay work limit"
#define K81_BOUND "legacy bound handler closes a block it did not open or its exit is not the compiler's jump spelling"
const char *py_k81_exit(py_source *s, const py_code *c, const py_try_region *r, const exception_handler *h, uint32_t join)
{
    if (!legacy(c)) return NULL;
    const py_op *ops = c->norm.ops;
    if (r->dispatch && r->after > r->dispatch && r->after < c->norm.count && r->cleanup + 1 == r->after
        && ops[r->cleanup].raw.id == OP(END_FINALLY) && jump(ops + r->after))
    {
        /* The exit of the protected body. The compiler names the instruction
         * behind the handlers; when that is an unconditional jump the pass
         * threads the exit unless the address does not fit, and no else
         * suite starts with a forward jump of its own. */
        const py_op *e = ops + r->dispatch - 1;
        if (jump(e) && e->raw.id == OP(JUMP_FORWARD)
            && (e->target == r->after ? unthreaded(c, r->dispatch - 1) : e->target > r->after && ops[r->after].target > r->after)) return K81_EXIT;
    }
    if (!h->first || h->end > c->norm.count) return NULL;
    if (!h->name)
    {
        /* A typed handler without a name: these releases close no block in
         * front of a return, break or continue of the suite, so the suite
         * in front of the handler's own POP_EXCEPT (the whole suite when a
         * return removed that) closes only what it opened. */
        uint32_t stop = h->pop == PY_NO_INDEX && h->tail == PY_NO_INDEX ? h->end
            : h->pop != PY_NO_INDEX - 1 && h->pop > h->first && h->pop < h->end && ops[h->pop].raw.id == OP(POP_EXCEPT) ? h->pop : 0;
        if (h->bare || stop <= h->first) return NULL;
        /* The handler's POP_EXCEPT is followed by its exit jump. A value
         * returned from the suite is returned in front of it. */
        if (stop == h->pop && ops[stop + 1].raw.id == OP(RETURN_VALUE)) return K81_PLAIN;
        return stop - h->first <= K81_SPAN && !replay(s, c, h->first, stop, true) ? (s->work ? K81_PLAIN : K81_WORK) : NULL;
    }
    const py_legacy_cleanup *b = py_legacy_cleanup_setup(&c->norm, h->first - 1);
    if (!b || !b->binding || b->first + 1 != h->first || b->body_end > b->dispatch || b->dispatch >= c->norm.count
        || b->end >= c->norm.count) return NULL;
    /* The handler ends at its exit jump (K69, K81) or, when the suite
     * completes through the cleanup, at the cleanup's POP_BLOCK. */
    bool whole = b->dispatch <= h->end;
    if (!whole && h->end != b->body_end) return NULL;
    /* Only a return lets the pass delete the suite's own block closes. */
    if (whole && b->body_end == b->dispatch && ops[b->dispatch - 1].raw.id != OP(RETURN_VALUE)) return K81_BOUND;
    /* No POP_BLOCK or POP_EXCEPT in the suite closes the name cleanup's own
     * block or the handler block: only the instructions behind the suite do.
     * A suite beyond the replay span is not claimed either way. */
    if (b->body_end > h->first && b->body_end - h->first <= K81_SPAN
        && !replay(s, c, h->first, b->body_end, true)) return s->work ? K81_BOUND : K81_WORK;
    uint32_t pc;
    if (whole)
    {
        if (h->tail == PY_NO_INDEX || h->tail == PY_NO_INDEX - 1 || h->tail + 1 != h->end) return NULL;
        pc = h->tail;
    }
    else pc = b->end + (c->view.mode == PY(6) ? 1u : 2u);
    if (pc >= c->norm.count || !jump(ops + pc)) return NULL;
    uint32_t target = ops[pc].target;
    if (target >= c->norm.count || r->after == PY_NO_INDEX || r->after <= pc || r->after >= c->norm.count) return NULL;
    bool mine = whole && admitted(s, c, b, pc);
    if (ops[pc].raw.id == OP(JUMP_FORWARD))
    {
        /* A jump to a jump stays only when the absolute address of the
         * final target does not fit this instruction. */
        if (unthreaded(c, pc)) return K81_BOUND;
        if (!mine) return NULL;
        return target >= r->after && ops[target].raw.id != OP(RETURN_VALUE) ? NULL : K81_BOUND;
    }
    if (target <= pc && !mine) return NULL;
    /* JUMP_ABSOLUTE: threaded through the unconditional jump at the end of
     * the complete statement: behind the handlers, or behind an else suite. */
    bool placed = false;
    if (jump(ops + r->after))
    {
        placed = true;
        if (witness(ops, r->after, target)) return NULL;
    }
    if (join > r->after && join < c->norm.count && jump(ops + join))
    {
        placed = true;
        if (witness(ops, join, target)) return NULL;
    }
    if (placed) return K81_BOUND;
    /* The statement end is not known here (an else suite follows the
     * handlers). The jump is searched up to the end of the innermost block
     * that holds the statement, never in an enclosing loop. */
    uint32_t level = 0;
    for (uint32_t j = r->after; j < c->norm.count; ++j)
    {
        if (!tick(s)) return K81_WORK;
        if (target > pc && j >= target) break;
        if ((ops[j].flags & PY_SETUP) || ops[j].raw.id == OP(SETUP_LOOP)) ++level;
        else if (ops[j].raw.id == OP(POP_BLOCK))
        {
            if (!level) break;
            --level;
        }
        if (witness(ops, j, target)) return NULL;
    }
    return K81_BOUND;
}
