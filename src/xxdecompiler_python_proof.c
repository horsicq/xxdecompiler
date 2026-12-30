/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_k86.h" /* K86 */
#include "xxdecompiler_python_proof.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_r4.h"
#include "xxdecompiler_python_k58.h"
#include "xxdecompiler_python_table_proof.h"
#include "xxdecompiler_python_k71.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define NAME_CAP 64

static bool work(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
static bool print_work(py_source *s)
{
    if (!s->print_work) return false;
    --s->print_work;
    return true;
}
/* Compare two marshal strings without copying them. 1 equal, 0 different,
 * -1 when either object is not a readable string. */
static int same_text(py_source *s, xxbyte_python_object a, xxbyte_python_object b)
{
    xxbyte_python_object_desc x, y;
    const uint8_t *p, *q;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK
        || x.kind != XXBYTE_PYTHON_OBJECT_STR || y.kind != XXBYTE_PYTHON_OBJECT_STR) return -1;
    if (x.count != y.count) return 0;
    if (!x.count) return 1;
    if (xxbyte_python_string_bytes(s->file, a, 0, x.count, &p) != XXBYTE_STATUS_OK
        || xxbyte_python_string_bytes(s->file, b, 0, y.count, &q) != XXBYTE_STATUS_OK) return -1;
    return !memcmp(p, q, x.count);
}
static bool table_name(py_source *s, const py_code *c, uint32_t slot, xxbyte_python_object *name)
{
    return xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, name) == XXBYTE_STATUS_OK;
}

/* Instructions that the installed compilers leave outside the exception
 * table although a handler is active (observed over the full standard
 * libraries): none of them calls into user code. */
static bool silent(const py_code *c, const py_op *p)
{
    if (p->id == OP(NOP) || p->id == OP(POP_EXCEPT) || p->id == OP(SWAP)) return true;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12)) return false;
    if ((p->flags & (PY_JUMP | PY_COND)) == PY_JUMP) return true;
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && (p->flags & PY_POP);
}
static bool varint(const uint8_t *bytes, size_t size, size_t *at, uint32_t *value)
{
    uint32_t x = 0;
    unsigned steps = 0;
    uint8_t b;
    do
    {
        if (*at >= size || ++steps > 6 || x > (UINT32_MAX >> 6)) return false;
        b = bytes[(*at)++];
        x = (x << 6) | (b & 63);
    } while (b & 64);
    *value = x;
    return true;
}
/* The complete table of the code object. The recovery graph of a generator
 * omits its suspension and wrapper entries; coverage needs all of them.
 * Returns false on a work or allocation limit; a malformed table was already
 * refused by the graph builder and gives an empty result here. */
static bool raw_entries(py_source *s, const py_code *c, py_exception **out, size_t *count)
{
    const xxbyte_python_code_view *v = &c->view;
    const py_norm *n = &c->norm;
    size_t at = 0, cap = v->exception_table_size / 4 + 1;
    *count = 0;
    *out = (py_exception *)xdc_arena_alloc(&s->arena, cap * sizeof(**out));
    if (!*out) return false;
    while (at < v->exception_table_size && *count < cap)
    {
        uint32_t start, length, target, dl;
        py_exception *e = *out + *count;
        if (!work(s)) return false;
        if (!varint(v->exception_table, v->exception_table_size, &at, &start)
            || !varint(v->exception_table, v->exception_table_size, &at, &length)
            || !varint(v->exception_table, v->exception_table_size, &at, &target)
            || !varint(v->exception_table, v->exception_table_size, &at, &dl) || !length || start >= n->units
            || length > n->units - 1 - start || target >= n->units - 1 || n->offsets[start] == PY_NO_INDEX
            || n->offsets[start + length] == PY_NO_INDEX || n->offsets[target] == PY_NO_INDEX)
        {
            *count = 0;
            return true;
        }
        e->first = n->offsets[start];
        e->end = n->offsets[start + length];
        e->target = n->offsets[target];
        e->depth = dl >> 1;
        e->lasti = dl & 1;
        e->handler_items = 1;
        if (e->first > e->end || e->end > n->count)
        {
            *count = 0;
            return true;
        }
        ++*count;
    }
    return true;
}
/* Between PUSH_EXC_INFO and the POP_EXCEPT of each normal path the handled
 * exception is live: the printed handler, finally or with suite restores it
 * when anything raises. An instruction there without an exception entry
 * would instead leave the saved exception state behind. */
static bool handlers_covered(py_source *s, py_code *c)
{
    size_t count = c->norm.count, handlers = 0;
    const py_op *ops = c->norm.ops;
    for (size_t pc = 0; pc < count; pc++) handlers += ops[pc].id == OP(PUSH_EXC_INFO);
    if (!handlers) return true;
    uint8_t *covered = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    uint32_t *seen = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*seen));
    uint32_t *stack = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*stack));
    py_exception *entries;
    size_t entry_count;
    if (!covered || !seen || !stack || !raw_entries(s, c, &entries, &entry_count)) goto limit;
    memset(covered, 0, count);
    memset(seen, 0, count * sizeof(*seen));
    for (size_t i = 0; i < entry_count; i++)
    {
        const py_exception *e = entries + i;
        if (s->work < e->end - e->first) goto limit;
        s->work -= e->end - e->first;
        memset(covered + e->first, 1, e->end - e->first);
    }
    for (uint32_t entry = 0; entry < count; entry++)
    {
        if (ops[entry].id != OP(PUSH_EXC_INFO)) continue;
        size_t top = 0;
        stack[top++] = entry;
        while (top)
        {
            uint32_t pc = stack[--top];
            /* Each instruction is pushed at most once for one handler. */
            for (; pc < count && seen[pc] != entry + 1; pc++)
            {
                const py_op *p = ops + pc;
                if (!work(s)) goto limit;
                seen[pc] = entry + 1;
                if (!covered[pc] && !silent(c, p))
                {
                    py_reason(c->result, p, "instruction inside a live exception handler has no unwind entry");
                    return false;
                }
                if (p->id == OP(POP_EXCEPT) || (p->flags & PY_STOP)) break;
                if (!(p->flags & PY_JUMP)) continue;
                if (p->target < count && seen[p->target] != entry + 1 && top < count) stack[top++] = p->target;
                if (!(p->flags & PY_COND)) break;
            }
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
/* A protected body is one or more ranges with the same handler. The gaps
 * between them are nested regions (their own entries), silent instructions
 * and the cleanup copies of enclosing statements on paths that leave the
 * body for good. An unprotected instruction from which forward flow comes
 * back under the same handler is none of these: the printed body would
 * protect it. Backward jumps are not followed (a continue re-enters the
 * body in the next iteration). */
static bool bodies_covered(py_source *s, py_code *c)
{
    size_t count = c->norm.count;
    const py_op *ops = c->norm.ops;
    if (!c->view.exception_table_size) return true;
    uint32_t *owner = (uint32_t *)xdc_arena_alloc(&s->arena, count * sizeof(*owner));
    uint8_t *reach = (uint8_t *)xdc_arena_alloc(&s->arena, count);
    py_exception *entries;
    size_t entry_count;
    if (!owner || !reach || !raw_entries(s, c, &entries, &entry_count)) goto limit;
    for (size_t pc = 0; pc < count; pc++) owner[pc] = PY_NO_INDEX;
    for (size_t i = 0; i < entry_count; i++)
    {
        const py_exception *e = entries + i;
        if (s->work < e->end - e->first) goto limit;
        s->work -= e->end - e->first;
        for (uint32_t pc = e->first; pc < e->end; pc++) owner[pc] = e->target;
    }
    for (size_t i = 0; i < entry_count; i++)
    {
        const py_exception *e = entries + i;
        uint32_t low = e->first, high = e->end;
        bool first = true;
        if (e->lasti) continue;
        for (size_t j = 0; j < entry_count; j++)
        {
            const py_exception *o = entries + j;
            if (!work(s)) goto limit;
            if (o->lasti || o->target != e->target) continue;
            if (j < i) first = false;
            if (o->first < low) low = o->first;
            if (o->end > high) high = o->end;
        }
        if (!first) continue;
        for (uint32_t pc = high; pc-- > low;)
        {
            const py_op *p = ops + pc;
            if (!work(s)) goto limit;
            bool inside = owner[pc] == e->target;
            if (!inside && !(p->flags & PY_STOP) && (p->flags & (PY_JUMP | PY_COND)) != PY_JUMP && pc + 1 < high) inside = reach[pc + 1];
            if (!inside && (p->flags & PY_JUMP) && p->target > pc && p->target < high) inside = reach[p->target];
            reach[pc] = inside;
            if (inside && owner[pc] == PY_NO_INDEX && !silent(c, p))
            {
                py_reason(c->result, p, "instruction inside a protected body has no unwind entry");
                return false;
            }
            /* R3: another handler inside the body belongs to a nested
             * statement only when that handler itself (through its unwind
             * entries) unwinds into this body's handler. A handler that does
             * not, such as the enclosing manager's, leaves a hole that the
             * printed body would protect. */
            if (inside && owner[pc] != PY_NO_INDEX && owner[pc] != e->target && !silent(c, p))
            {
                uint32_t h = owner[pc];
                for (unsigned depth = 0; h != e->target && h < count && depth < 32; depth++)
                {
                    if (!work(s)) goto limit;
                    h = owner[h];
                }
                if (h != e->target)
                {
                    py_reason(c->result, p, "instruction inside a protected body unwinds to an enclosing handler");
                    return false;
                }
            }
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}
/* A lambda has no docstring: the 3.6-3.13 compilers reserve constant slot
 * zero as None. 3.14 reserves no slot: it marks a real docstring with
 * CO_HAS_DOCSTRING, which only a def or class body with a string in slot zero
 * can carry. */
static bool lambda_slot(py_source *s, py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 14))
    {
        if (!(c->view.metadata.flags & 0x4000000u)) return true;
        if (name && name[0] != '<' && c->view.metadata.const_count
            && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK
            && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_STR) return true;
        py_reason(c->result, NULL, "docstring flag without a def docstring in constant slot zero");
        /* An impossible child flag has no faithful opaque signature. Do not
         * publish a structured parent around that incompatible interface. */
        if (s->root < s->count && c != s->codes + s->root)
            py_reason(s->codes[s->root].result, NULL, "child docstring flag has no representable opaque interface");
        return false;
    }
    if (!name || strcmp(name, "<lambda>") || !c->view.metadata.const_count) return true;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK && d.kind == XXBYTE_PYTHON_OBJECT_NONE) return true;
    py_reason(c->result, NULL, "lambda constant slot zero is not the compiler's reserved None");
    return false;
}
static bool backedges(py_source *s, py_code *c);
bool py_input_proof(py_source *s, py_code *c)
{
    size_t parent = c->parent;
    for (unsigned depth = 0; parent < s->count && depth < 65; depth++)
    {
        if (!work(s)) return false;
        if (s->codes[parent].damaged_refused)
        {
            const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (name)
                for (size_t sibling = 0; sibling < s->count; sibling++)
                {
                    if (!work(s)) return false;
                    if (s->codes + sibling == c || s->codes[sibling].parent != c->parent) continue;
                    const char *other = py_text(s, s->codes[sibling].view.members[XXBYTE_PYTHON_CODE_NAME], false);
                    if (other && !strcmp(name, other))
                    {
                        py_reason(c->result, NULL, "damaged ancestor: detached sibling names are ambiguous without creation sites");
                        return false;
                    }
                }
            py_reason(c->result, NULL, "damaged ancestor has no trusted creation site");
            return false;
        }
        parent = s->codes[parent].parent;
    }
    if (c->damaged_refused || c->proof_refused)
    {
        py_reason(c->result, NULL, "per-code input proof previously refused recovery");
        return false;
    }
    if (!py_damaged_code(s, c)) { c->damaged_refused = true; return false; }
    if (!py_proof_code(s, c)) { c->proof_refused = true; return false; }
    return true;
}
bool py_proof_test(const py_code *c, uint32_t pc)
{
    if (pc >= c->norm.count) return false;
    const py_op *test = c->norm.ops + pc;
    if (test->id != OP(POP_JUMP_IF_NONE) && test->id != OP(POP_JUMP_IF_NOT_NONE)) return true;
    if (!pc) return false;
    const py_op *producer = test - 1;
    return producer->id != OP(TO_BOOL)
        && !(producer->id == OP(COMPARE_OP) && (producer->flags & PY_BOOL));
}
bool py_proof_code(py_source *s, py_code *c)
{
    if (!py_r4_decisions(s, c) || !py_r4_cleanup(s, c) || !py_r4_locals(s, c)) return false;
    if (!py_k58_input(s, c)) return false;
    if (!py_k86_exit_copy310(s, c)) return false; /* K86 */
    for (uint32_t pc = 0; pc < c->norm.count; pc++)
    {
        if (!work(s)) return false;
        if (!py_k71_input_op(c, pc)) return false;
        if (!py_k86_input_op(s, c, pc)) return false; /* K86 */
        if (!py_proof_test(c, pc))
        {
            py_reason(c->result, c->norm.ops + pc, "None test consumes an erased truth conversion");
            return false;
        }
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
    {
        if (!s->legacy_future_checked)
        {
            s->legacy_future_checked = true;
            s->legacy_future_valid = true;
            for (size_t i = 0; i < s->count; i++)
            {
                if (!work(s)) { s->legacy_future_valid = false; break; }
                uint32_t flags = s->codes[i].view.metadata.flags;
                if ((flags & ~(0xfe000u | 0x3ffu))
                    || ((flags ^ s->codes[s->root].view.metadata.flags) & 0xfe000u))
                    s->legacy_future_valid = false;
            }
        }
        if (!s->legacy_future_valid)
        {
            py_reason(c->result, NULL, "3.6 unit contains future flags that cannot share one emitted compilation context");
            return false;
        }
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6)
        && (c->view.metadata.flags & ~(0xfe000u | 0x3ffu)))
    {
        py_reason(c->result, NULL, "3.6 flags contain an unrepresentable release-specific future bit");
        return false;
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && c == s->codes + s->root)
    {
        bool imported = false, future = false;
        for (size_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!work(s)) return false;
            const py_op *op = c->norm.ops + pc;
            if (op->id == OP(IMPORT_NAME) || op->id == OP(IMPORT_FROM))
            {
                xxbyte_python_object object;
                if (!table_name(s, c, op->arg, &object)) return false;
                const char *name = py_text(s, object, false);
                if (!name) return false;
                if (op->id == OP(IMPORT_NAME)) future = !strcmp(name, "__future__");
                else if (future && !strcmp(name, "generator_stop")) imported = true;
            }
            if (op->id == OP(POP_TOP)) future = false;
        }
        if (imported != ((c->view.metadata.flags & 0x80000u) != 0))
        {
            py_reason(c->result, NULL, "3.6 generator_stop future flag lacks a matching emitted import");
            return false;
        }
    }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
        for (size_t child = c->detached_first; child < s->count; child = s->codes[child].detached_next)
        {
            if (!work(s)) return false;
            if (((c->view.metadata.flags ^ s->codes[child].view.metadata.flags) & 0xfe000u)
                || (s->codes[child].view.metadata.flags & ~(0xfe000u | 0x3ffu)))
            {
                py_reason(c->result, NULL, "3.6 child generator_stop future flag cannot be recreated at its definition site");
                return false;
            }
        }
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6)
        && ((c->view.metadata.flags ^ s->codes[s->root].view.metadata.flags) & 0xfe000u))
    {
        py_reason(c->result, NULL, "3.6 generator_stop future flag differs from the emitted module context");
        return false;
    }
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9))
    {
        uint32_t count = c->view.metadata.const_count;
        uint8_t *seen = xdc_arena_alloc(&s->arena, (size_t)count + 1);
        if (!seen) return false;
        memset(seen, 0, (size_t)count + 1);
        for (size_t pc = 0; pc < c->norm.count; pc++)
        {
            const py_op *op = c->norm.ops + pc;
            if (!work(s)) return false;
            if (op->id != OP(LOAD_CONST) || op->arg >= count || seen[op->arg]) continue;
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], op->arg, &object) != XXBYTE_STATUS_OK) return false;
            xxbyte_python_object_desc value;
            if (xxbyte_python_object_info(s->file, object, &value) != XXBYTE_STATUS_OK) return false;
            /* K40: an appended fold result is recreated by its rebuilt
             * expression and is never shared with a source constant. */
            if (py_fold36_appended(s, c, op->arg)) continue;
            /* The 3.6 peephole pass appends one negative literal per use.
             * Those equal slots are recreated by printing each unary minus.
             * Containers/code have their own construction histories. */
            if (value.kind == XXBYTE_PYTHON_OBJECT_TUPLE || value.kind == XXBYTE_PYTHON_OBJECT_CODE
                || (c->view.mode == XXBYTE_PYTHON_MODE(3, 6)
                    && (((value.kind == XXBYTE_PYTHON_OBJECT_INT || value.kind == XXBYTE_PYTHON_OBJECT_LONG)
                            && (value.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && value.int64_value < 0)
                        || (value.kind == XXBYTE_PYTHON_OBJECT_FLOAT && (value.real_bits >> 63))
                        || (value.kind == XXBYTE_PYTHON_OBJECT_COMPLEX && (value.real_bits || (value.imag_bits >> 63))))))
            { seen[op->arg] = 1; continue; }
            for (uint32_t slot = 0; slot < count; slot++)
            {
                xxbyte_python_object prior;
                if (!work(s)) return false;
                if (!seen[slot]) continue;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &prior) != XXBYTE_STATUS_OK) return false;
                bool nan_value = (value.kind == XXBYTE_PYTHON_OBJECT_FLOAT
                        && (value.real_bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000)
                        && (value.real_bits & UINT64_C(0x000fffffffffffff)))
                    || (value.kind == XXBYTE_PYTHON_OBJECT_COMPLEX
                        && (((value.real_bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000)
                                && (value.real_bits & UINT64_C(0x000fffffffffffff)))
                            || ((value.imag_bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000)
                                && (value.imag_bits & UINT64_C(0x000fffffffffffff)))));
                if (!nan_value && py_legacy_constant_match(s, prior, object))
                {
                    py_reason(c->result, op, "legacy duplicate constant slots lack compiler deduplication provenance");
                    return false;
                }
            }
            seen[op->arg] = 1;
        }
    }
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    if (!lambda_slot(s, c)) return false;
    /* Through 3.10 protection is the block stack (SETUP_*), validated by the
     * exception graph itself; the jump and table rules start with 3.11. */
    if (c->view.mode <= XXBYTE_PYTHON_MODE(3, 10)) return true;
    return backedges(s, c) && handlers_covered(s, c) && bodies_covered(s, c) && py_table_proof(s, c);
}
/* 3.12+ lay out the break continuation before the hidden async-iteration
 * cleanup. The out-of-line else falls back to precisely that continuation,
 * immediately after the iterator discard. The generator proof has already
 * checked the hidden handlers and the enclosing StopIteration wrapper. */
uint32_t py_async_else_header(const py_code *c, uint32_t tail)
{
    const py_op *ops = c->norm.ops;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || !c->norm.generator || c->exception_count
        || tail >= c->norm.count || c->norm.count - tail != 3 || !(ops[tail + 1].flags & PY_GEN_SKIP)
        || !(ops[tail + 2].flags & PY_GEN_SKIP) || !ops[tail].gen_gap
        || ops[tail].id != (c->view.mode == XXBYTE_PYTHON_MODE(3, 12) ? OP(JUMP_BACKWARD) : OP(JUMP_BACKWARD_NO_INTERRUPT)))
        return PY_NO_INDEX;
    uint32_t join = ops[tail].target;
    if (join < 3 || join >= tail || ops[join - 1].id != OP(POP_TOP)
        || ops[join - 2].id != OP(JUMP_BACKWARD) || ops[join - 3].id != OP(POP_JUMP_IF_TRUE)
        || ops[join - 3].target != join - 1) return PY_NO_INDEX;
    uint32_t header = ops[join - 2].target;
    if (header >= join - 3 || !(ops[header].flags & PY_ASYNC_FOR)) return PY_NO_INDEX;
    uint32_t normal = ops[header].target;
    if (normal >= tail - 1 || normal <= join + 2 || ops[normal].raw.id != OP(END_ASYNC_FOR)
        || !(ops[normal].flags & PY_GEN_SKIP) || !(ops[normal - 1].flags & PY_GEN_SKIP)
        || !(ops[normal - 2].flags & PY_GEN_SKIP) || ops[normal - 2].raw.id != OP(CLEANUP_THROW)
        || ops[normal - 3].id != OP(RETURN_VALUE)) return PY_NO_INDEX;
    return header;
}
static bool backedges(py_source *s, py_code *c)
{
    const py_op *ops = c->norm.ops;
    for (size_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *p = ops + pc;
        if (p->id != OP(JUMP_BACKWARD) && p->id != OP(JUMP_BACKWARD_NO_INTERRUPT)) continue;
        if (!work(s))
        {
            py_reason(c->result, NULL, "source node/allocation/work limit");
            return false;
        }
        if (p->target >= c->norm.count) return false;
        uint32_t target = ops[p->target].id;
        if (p->id == OP(JUMP_BACKWARD))
        {
            if (target != OP(SEND)) continue;
            py_reason(c->result, p, "send loop is closed by an interruptible backward jump");
            return false;
        }
        if (target == OP(SEND) || py_async_else_header(c, (uint32_t)pc) != PY_NO_INDEX) continue;
        /* 3.13 keeps an uninterruptible jump when a handler or protected
         * exit continues backward; only such code has exception entries. */
        if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && c->exception_count && target != OP(FOR_ITER)) continue;
        py_reason(c->result, p, "uninterruptible backward jump is not a send-loop or protected-exit edge");
        return false;
    }
    return true;
}

bool py_proof_anchor(py_source *s, const py_code *c)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    return c->view.metadata.const_count
        && xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) == XXBYTE_STATUS_OK
        && xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK
        && (d.kind == XXBYTE_PYTHON_OBJECT_NONE || d.kind == XXBYTE_PYTHON_OBJECT_STR);
}

bool py_proof_parameters(py_source *s, const py_code *c, size_t *budget)
{
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t count = (size_t)m->argcount + (size_t)m->kwonlyargcount + ((m->flags & 4u) != 0) + ((m->flags & 8u) != 0);
    if (count > m->fast_count || !c->locals) return count == 0;
    if (!py_legacy_test_parameters(s, c, budget, count)) return false;
    for (size_t i = 1; i < count; i++)
        for (size_t j = 0; j < i; j++)
        {
            if (!*budget) return false;
            --*budget;
            if (same_text(s, c->locals[i], c->locals[j]) != 0) return false;
        }
    return true;
}

static bool cell_binding_target(py_source *s, const py_expr *e, const char *name, unsigned depth, bool *found)
{
    if (!e || *found) return true;
    if (depth > 64 || !work(s)) return false;
    if (e->kind == PE_NAME && e->text && !strcmp(e->text, name)) { *found = true; return true; }
    if (e->kind == PE_STAR) return cell_binding_target(s, e->a, name, depth + 1, found);
    if (e->kind == PE_TUPLE || e->kind == PE_LIST)
        for (size_t i = 0; i < e->count && e->items && !*found; i++)
            if (!cell_binding_target(s, e->items[i], name, depth + 1, found)) return false;
    return true;
}
static bool cell_walrus_expr(py_source *s, const py_code *scope, const py_expr *e, const char *name,
    xxbyte_python_object object, unsigned depth, bool *found)
{
    if (!e || *found) return true;
    if (depth > 64 || !work(s)) return false;
    if (e->kind == PE_WALRUS && !cell_binding_target(s, e->a, name, depth + 1, found)) return false;
    /* PEP 572: a walrus in an implicit generator scope declares the binding
     * in its containing scope. An ordinary nested def does not. */
    if (e->kind == PE_GENEXPR && e->code < s->count)
    {
        const py_code *child = s->codes + e->code;
        bool free = false;
        if (child->parent == (size_t)(scope - s->codes) && child->state == 2 && child->genexpr
            && child->locals && child->kinds)
        {
            for (uint32_t slot = 0; slot < child->view.metadata.fast_count; slot++)
            {
                if (!work(s)) return false;
                if ((child->kinds[slot] & 128u) && same_text(s, child->locals[slot], object) == 1) free = true;
            }
            if (free && (!cell_walrus_expr(s, child, child->gen_value, name, object, depth + 1, found)
                || !cell_walrus_expr(s, child, child->gen_clauses, name, object, depth + 1, found))) return false;
        }
    }
    if (!cell_walrus_expr(s, scope, e->a, name, object, depth + 1, found)
        || !cell_walrus_expr(s, scope, e->b, name, object, depth + 1, found)
        || !cell_walrus_expr(s, scope, e->c, name, object, depth + 1, found)
        || !cell_walrus_expr(s, scope, e->type_params, name, object, depth + 1, found)) return false;
    for (size_t i = 0; i < e->count && e->items && !*found; i++)
        if (!cell_walrus_expr(s, scope, e->items[i], name, object, depth + 1, found)) return false;
    for (const py_comp_clause *cl = e->clauses; cl && !*found; cl = cl->next)
        if (!work(s) || !cell_walrus_expr(s, scope, cl->target, name, object, depth + 1, found)
            || !cell_walrus_expr(s, scope, cl->value, name, object, depth + 1, found)) return false;
    return true;
}
static bool cell_binding_suite(py_source *s, const py_code *scope, const py_stmt *st, const char *name,
    xxbyte_python_object object, unsigned depth, bool *found)
{
    if (depth > 64) return false;
    for (; st && !*found; st = st->next)
    {
        if (!work(s)) return false;
        const py_expr *target = st->kind == PS_ASSIGN || st->kind == PS_DELETE || st->kind == PS_ANNOTATE
            || st->kind == PS_DEF || st->kind == PS_TYPE_ALIAS || st->kind == PS_IMPORT || st->kind == PS_FOR
            ? st->a : st->kind == PS_WITH ? st->b : NULL;
        if (!cell_binding_target(s, target, name, depth + 1, found)
            || !cell_walrus_expr(s, scope, st->a, name, object, depth + 1, found)
            || !cell_walrus_expr(s, scope, st->b, name, object, depth + 1, found)
            || !cell_walrus_expr(s, scope, st->c, name, object, depth + 1, found)
            || !cell_binding_suite(s, scope, st->body, name, object, depth + 1, found)
            || !cell_binding_suite(s, scope, st->orelse, name, object, depth + 1, found)
            || !cell_binding_suite(s, scope, st->finalbody, name, object, depth + 1, found)) return false;
        for (const py_handler *h = st->handlers; h && !*found; h = h->next)
            if (!work(s) || !cell_binding_target(s, h->name, name, depth + 1, found)
                || !cell_binding_suite(s, scope, h->body, name, object, depth + 1, found)) return false;
    }
    return true;
}
static bool cell_capture_expr(py_source *s, const py_code *c, xxbyte_python_object name,
    const py_expr *e, unsigned depth, bool *found)
{
    if (!e || *found) return true;
    if (depth > 64 || !work(s)) return false;
    if ((e->kind == PE_FUNCTION || e->kind == PE_GENEXPR
            || (e->kind == PE_COMPREHENSION && (e->flags & 1))) && e->code < s->count)
    {
        const py_code *child = s->codes + e->code;
        if (child->parent == (size_t)(c - s->codes) && child->locals && child->kinds)
            for (uint32_t slot = 0; slot < child->view.metadata.fast_count; slot++)
            {
                if (!work(s)) return false;
                if ((child->kinds[slot] & 128u) && same_text(s, child->locals[slot], name) == 1)
                { *found = true; return true; }
            }
    }
    if (!cell_capture_expr(s, c, name, e->a, depth + 1, found)
        || !cell_capture_expr(s, c, name, e->b, depth + 1, found)
        || !cell_capture_expr(s, c, name, e->c, depth + 1, found)
        || !cell_capture_expr(s, c, name, e->type_params, depth + 1, found)
        || !cell_capture_expr(s, c, name, e->deferred_annotations, depth + 1, found)) return false;
    for (size_t i = 0; i < e->count && e->items && !*found; i++)
        if (!cell_capture_expr(s, c, name, e->items[i], depth + 1, found)) return false;
    for (const py_comp_clause *cl = e->clauses; cl && !*found; cl = cl->next)
        if (!work(s) || !cell_capture_expr(s, c, name, cl->target, depth + 1, found)
            || !cell_capture_expr(s, c, name, cl->value, depth + 1, found)) return false;
    return true;
}
static bool cell_capture_suite(py_source *s, const py_code *c, xxbyte_python_object name,
    const py_stmt *st, unsigned depth, bool *found)
{
    if (depth > 64) return false;
    for (; st && !*found; st = st->next)
    {
        if (!work(s) || !cell_capture_expr(s, c, name, st->a, depth + 1, found)
            || !cell_capture_expr(s, c, name, st->b, depth + 1, found)
            || !cell_capture_expr(s, c, name, st->c, depth + 1, found)
            || !cell_capture_suite(s, c, name, st->body, depth + 1, found)
            || !cell_capture_suite(s, c, name, st->orelse, depth + 1, found)
            || !cell_capture_suite(s, c, name, st->finalbody, depth + 1, found)) return false;
        for (const py_handler *h = st->handlers; h && !*found; h = h->next)
            if (!work(s) || !cell_capture_expr(s, c, name, h->type, depth + 1, found)
                || !cell_capture_expr(s, c, name, h->name, depth + 1, found)
                || !cell_capture_suite(s, c, name, h->body, depth + 1, found)) return false;
    }
    return true;
}
bool py_proof_cells(py_source *s, py_code *c)
{
    if (c->class_body || !(c->view.metadata.flags & 1u) || c->type_scope || c->type_class) return true;
    if (!c->locals || !c->kinds) goto limit;
    uint32_t parameters = c->view.metadata.argcount + c->view.metadata.kwonlyargcount
        + !!(c->view.metadata.flags & 4u) + !!(c->view.metadata.flags & 8u);
    for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
    {
        if (!(c->kinds[slot] & 64u)) continue;
        bool bound = false, captured = false;
        for (uint32_t p = 0; p < parameters; p++)
        {
            if (!work(s)) goto limit;
            if (same_text(s, c->locals[p], c->locals[slot]) == 1) bound = true;
        }
        for (size_t pc = 0; pc < c->norm.count; pc++)
        {
            if (!work(s)) goto limit;
            const py_op *op = c->norm.ops + pc;
            if (op->arg == slot && c->owners[pc] && !(op->flags & (PY_GEN_SKIP | PY_LEGACY_DEAD))
                && (op->id == OP(STORE_DEREF) || op->id == OP(DELETE_DEREF)
                    || op->id == OP(STORE_FAST) || op->id == OP(DELETE_FAST))) bound = true;
            if (op->arg == slot && c->owners[pc] && !(op->flags & (PY_GEN_SKIP | PY_LEGACY_DEAD))
                && (op->id == OP(LOAD_CLOSURE) || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13)
                    && op->id == OP(LOAD_FAST)))) captured = true;
        }
        for (size_t child = c->detached_first; child < s->count; child = s->codes[child].detached_next)
        {
            const py_code *d = s->codes + child;
            if (!work(s)) goto limit;
            if (!d->creation_count || !d->kinds || !d->locals) continue;
            for (uint32_t p = 0; p < d->view.metadata.fast_count; p++)
            {
                if (!work(s)) goto limit;
                if ((d->kinds[p] & 128u) && same_text(s, d->locals[p], c->locals[slot]) == 1) captured = true;
            }
        }
        /* Protocol adapters can consume a genexpr's closure construction as
         * machinery. Its surviving expression still proves the capture. */
        if (!bound)
        {
            const char *name = py_text(s, c->locals[slot], false);
            if (!name || !cell_binding_suite(s, c, c->first, name, c->locals[slot], 0, &bound)
                || !cell_walrus_expr(s, c, c->return_value, name, c->locals[slot], 0, &bound)) goto limit;
        }
        if (!captured && (!cell_capture_expr(s, c, c->locals[slot], c->return_value, 0, &captured)
            || !cell_capture_suite(s, c, c->locals[slot], c->first, 0, &captured))) goto limit;
        if (!bound || !captured)
        {
            py_reason(c->result, NULL, bound ? "local cell lacks a surviving capture source proof"
                : "local cell lacks a surviving binding source proof");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "local cell binding/capture proof work limit");
    return false;
}

int py_proof_cleanup_coverage(py_source *s, const py_code *c, uint32_t dispatch, uint32_t unwind, uint32_t depth)
{
    py_exception *entries;
    size_t entry_count;
    if (dispatch >= unwind || unwind > c->norm.count) return 0;
    if (!raw_entries(s, c, &entries, &entry_count)) return -1;
    for (uint32_t pc = dispatch; pc < unwind; pc++)
    {
        const py_exception *cover = NULL;
        for (size_t i = 0; i < entry_count; i++)
        {
            if (!work(s)) return -1;
            const py_exception *e = entries + i;
            if (e->first <= pc && pc < e->end)
            {
                /* The compiler gives each instruction one handler. */
                if (cover) return 0;
                cover = e;
            }
        }
        if (!cover)
        {
            if (silent(c, c->norm.ops + pc)) continue;
            return 0;
        }
        if (cover->target == unwind)
        {
            if (!cover->lasti || cover->depth != depth + 1) return 0;
        }
        else if (cover->target <= dispatch || cover->target > unwind) return 0;
    }
    return 1;
}

static bool annotated(py_source *s, const py_stmt *st, const char *name, unsigned depth, bool *found)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!work(s)) return false;
        if (st->kind == PS_ANNOTATE && st->a && st->a->kind == PE_NAME && st->a->text && !strcmp(st->a->text, name))
            *found = true;
        if (!annotated(s, st->body, name, depth + 1, found) || !annotated(s, st->orelse, name, depth + 1, found)
            || !annotated(s, st->finalbody, name, depth + 1, found)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!work(s) || !annotated(s, h->body, name, depth + 1, found)) return false;
    }
    return true;
}
bool py_proof_class_bindings(py_source *s, py_code *c)
{
    if (!c->class_body || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    const py_op *ops = c->norm.ops;
    for (size_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *p = ops + pc;
        /* Legacy release rows lower LOAD_CLASSDEREF to LOAD_DEREF. Its
         * class-namespace semantics remain in the raw instruction. */
        if (p->id != OP(LOAD_CLASSDEREF) && p->id != OP(LOAD_FROM_DICT_OR_DEREF)
            && p->raw.id != OP(LOAD_CLASSDEREF)) continue;
        if (!c->locals || p->arg >= c->view.metadata.fast_count) return false;
        bool repeated = false;
        for (size_t j = 0; j < pc; j++)
        {
            if (!work(s)) goto limit;
            repeated |= (ops[j].id == OP(LOAD_CLASSDEREF) || ops[j].id == OP(LOAD_FROM_DICT_OR_DEREF)) && ops[j].arg == p->arg;
        }
        if (repeated) continue;
        for (size_t j = 0; j < c->norm.count; j++)
        {
            const py_op *q = ops + j;
            if (!work(s)) goto limit;
            if (q->id != OP(STORE_NAME) && q->id != OP(DELETE_NAME) && q->id != OP(LOAD_NAME)
                && q->id != OP(STORE_GLOBAL) && q->id != OP(DELETE_GLOBAL) && q->id != OP(LOAD_GLOBAL)) continue;
            xxbyte_python_object name;
            if (!table_name(s, c, q->arg, &name) || same_text(s, name, c->locals[p->arg]) != 0)
            {
                py_reason(c->result, q, "class closure read conflicts with a class-local binding of the same name");
                return false;
            }
        }
        const char *text = py_text(s, c->locals[p->arg], false);
        bool found = false;
        if (!text) return false;
        /* A folded bare reference to this name would also read the
         * closure. It cannot regenerate an unused entry in co_names.
         * A live attribute with that spelling is independent. */
        for (size_t j = 0; c->dead_names && j < c->dead_names->count; ++j)
        {
            if (!work(s)) goto limit;
            const py_expr *name = c->dead_names->items[j];
            if (name->text && !strcmp(name->text, text))
            {
                py_reason(c->result, p, "class closure read cannot preserve an unused name slot of the same name");
                return false;
            }
        }
        if (!annotated(s, c->first, text, 0, &found)) goto limit;
        if (found)
        {
            py_reason(c->result, p, "class closure read conflicts with a class-local annotation of the same name");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "source node/allocation/work limit");
    return false;
}

static bool global_op(const py_op *p)
{
    return p->id == OP(LOAD_GLOBAL) || p->id == OP(STORE_GLOBAL) || p->id == OP(DELETE_GLOBAL);
}
static bool implicit_scope(py_source *s, const py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    return name && (c->view.metadata.flags & 1u)
        && (!strcmp(name, "<lambda>") || !strcmp(name, "<genexpr>") || py_comprehension_name(name));
}
static bool def_scope(py_source *s, const py_code *c)
{
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    return name && (c->view.metadata.flags & 1u) && name[0] != '<' && !c->type_scope && !c->type_class;
}
/* 1 when the scope has the name as a local, cell or free variable. */
static int binds(py_source *s, const py_code *c, xxbyte_python_object name)
{
    if (!c->kinds || !c->locals) return 0;
    for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
    {
        if (!print_work(s)) return -1;
        if (!(c->kinds[slot] & (32u | 64u | 128u))) continue;
        int same = same_text(s, c->locals[slot], name);
        if (same) return same;
    }
    return 0;
}
/* 1 when the scope itself uses the name through a global operation. With
 * stores only a store or delete counts: those always print a declaration. */
static int uses_global(py_source *s, const py_code *c, xxbyte_python_object name, bool stores)
{
    for (size_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if (!global_op(p) || (stores && p->id == OP(LOAD_GLOBAL))) continue;
        if (!print_work(s)) return -1;
        xxbyte_python_object other;
        if (!table_name(s, c, p->arg, &other)) return -1;
        int same = same_text(s, other, name);
        if (same) return same;
    }
    return 0;
}
/* 1 when a function scope above binds the name. */
static int bound_above(py_source *s, const py_code *c, xxbyte_python_object name)
{
    size_t at = c->parent;
    for (unsigned depth = 0; at < s->count && at != s->root; depth++)
    {
        if (depth == 64 || !print_work(s)) return -1;
        const py_code *scope = s->codes + at;
        if (scope->view.metadata.flags & 1u)
        {
            int bound = binds(s, scope, name);
            if (bound) return bound;
        }
        at = scope->parent;
    }
    return 0;
}
/* 1 global in the emitted source, 0 captured by an emitted binding, -1 limit. */
static int lexical_global(py_source *s, const py_code *c, xxbyte_python_object name)
{
    bool chain = true;
    size_t at = c->parent;
    for (unsigned depth = 0; at < s->count && at != s->root; depth++)
    {
        if (depth == 64 || !print_work(s)) return -1;
        const py_code *scope = s->codes + at;
        at = scope->parent;
        if (!(scope->view.metadata.flags & 1u))
        {
            /* A class body neither binds for nested scopes nor passes its own declarations down. */
            chain = false;
            continue;
        }
        int bound = binds(s, scope, name);
        if (bound) return bound < 0 ? -1 : 0;
        if (scope->body_printing && def_scope(s, scope))
        {
            /* The printed def declares the name for a direct implicit chain
             * and for its own global operations whenever a binding exists above. */
            if (chain) return 1;
            int own = uses_global(s, scope, name, false);
            if (own) return own;
        }
        if (!implicit_scope(s, scope)) chain = false;
    }
    return 1;
}
bool py_proof_implicit_globals(py_source *s, size_t index)
{
    if (index >= s->count) return false;
    py_code *c = s->codes + index;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)) return true;
    for (size_t pc = 0; pc < c->norm.count; pc++)
    {
        const py_op *p = c->norm.ops + pc;
        if (!global_op(p)) continue;
        xxbyte_python_object name;
        if (!print_work(s) || !table_name(s, c, p->arg, &name)) return false;
        int global = lexical_global(s, c, name);
        if (global < 0) return false;
        if (!global)
        {
            py_reason(c->result, p, "implicit child global lookup would bind to an enclosing lexical scope");
            return false;
        }
    }
    return true;
}
typedef struct declared
{
    xxbyte_python_object names[NAME_CAP];
    size_t count;
} declared;
static bool descend(py_source *s, xdc_writer *w, py_code *owner, const py_code *scope, declared *done, unsigned depth)
{
    if (depth > 64) return false;
    for (size_t i = scope->detached_first; i < s->count; i = s->codes[i].detached_next)
    {
        const py_code *child = s->codes + i;
        if (!print_work(s)) return false;
        if (!implicit_scope(s, child)) continue;
        for (size_t pc = 0; pc < child->norm.count; pc++)
        {
            const py_op *p = child->norm.ops + pc;
            if (!global_op(p)) continue;
            xxbyte_python_object name;
            if (!print_work(s) || !table_name(s, child, p->arg, &name)) return false;
            bool seen = false;
            for (size_t j = 0; j < done->count; j++)
            {
                int same = same_text(s, done->names[j], name);
                if (same < 0) return false;
                seen |= same != 0;
            }
            if (seen) continue;
            int state = binds(s, owner, name);
            if (state < 0) return false;
            /* A binding in the owner or in a scope between is a conflict that the child check refuses. */
            if (state) continue;
            if ((state = uses_global(s, owner, name, true)) < 0) return false;
            if (!state && (state = uses_global(s, owner, name, false)) != 0)
            {
                bool shadow = false;
                xxbyte_python_object other;
                if (state < 0) return false;
                /* The owner's own read prints the declaration under the existing rule. */
                for (size_t q = 0; q < owner->norm.count && !shadow; q++)
                    if (owner->norm.ops[q].id == OP(LOAD_GLOBAL) && table_name(s, owner, owner->norm.ops[q].arg, &other)
                        && same_text(s, other, name) == 1 && !py_scope_global_shadow(s, owner, owner->norm.ops[q].arg, &shadow)) return false;
                state = shadow;
            }
            if (state) continue;
            if ((state = bound_above(s, owner, name)) < 0) return false;
            if (!state) continue;
            const char *text = py_text(s, name, true);
            if (done->count == NAME_CAP || !text || !xdc_writer_write(w, "global ") || !xdc_writer_write(w, text)
                || !xdc_writer_write(w, "\n")) return false;
            done->names[done->count++] = name;
        }
        if (!descend(s, w, owner, child, done, depth + 1)) return false;
    }
    return true;
}
bool py_proof_descendant_globals(py_source *s, xdc_writer *w, py_code *c)
{
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14) || !def_scope(s, c)) return true;
    declared done;
    done.count = 0;
    return descend(s, w, c, c, &done, 0);
}
