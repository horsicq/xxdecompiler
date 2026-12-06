/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_legacy_history.h"
#include <stdint.h>
#include <string.h>

static bool legacy(const py_code *c)
{
    return c->view.mode >= XXBYTE_PYTHON_MODE(3, 6) && c->view.mode <= XXBYTE_PYTHON_MODE(3, 9);
}
static bool tick(py_source *s)
{
    if (!s->work) return false;
    --s->work;
    return true;
}
/* The independent pass recovers every body as an ordinary function first.
 * A comprehension body is no function body, so that attempt ends in a
 * region reason. Only such a region reason may be replaced by the
 * comprehension proof; admission, interface and history refusals stay. */
static bool region_reason(const char *reason)
{
    static const char region[] = "control-flow region is not a recovered branch/loop shape: ";
    static const char shape[] = "stack/creation-site shape is not safely representable";
    return !reason[0] || !strncmp(reason, region, sizeof(region) - 1) || !strcmp(reason, shape);
}
#define NESTED_CAP 64u
static bool eligible(py_source *s, const py_code *c)
{
    if (!legacy(c) || c->parent >= s->count || c->creation_expression
        || !c->norm.count || !c->locals || c->exception_count || c->damaged_refused || c->proof_refused
        || c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount || c->view.metadata.kwonlyargcount
        || c->view.metadata.flags & (4u | 8u | 0x20u | 0x80u | 0x200u)) return false;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    return name && py_comprehension_name(name) && region_reason(c->result->reason);
}
static void reset(py_code *c, bool inner)
{
    /* An inner scope's creation was counted once by the discarded attempt. */
    if (inner) c->creation_count = 0;
    c->state = 0;
    c->first = c->last = NULL;
    c->return_value = NULL;
    c->result->reason[0] = 0;
}
/* Nested comprehensions are recovered inline by their enclosing comprehension,
 * exactly as under a structured parent. Their own failed function-body
 * attempts are set aside first; every one is restored if the outer proof
 * declines. Only a chain of comprehension scopes below the candidate counts. */
static bool nested(py_source *s, size_t outer, size_t *list, size_t *count)
{
    *count = 0;
    for (size_t j = outer + 1; j < s->count; ++j)
    {
        if (!tick(s)) return false;
        size_t at = s->codes[j].parent;
        unsigned depth = 0;
        while (at < s->count && at != outer && at > outer && depth < 64)
        {
            const char *name = py_text(s, s->codes[at].view.members[XXBYTE_PYTHON_CODE_NAME], false);
            if (!name || !py_comprehension_name(name)) break;
            at = s->codes[at].parent;
            ++depth;
        }
        if (at != outer || !eligible(s, s->codes + j)) continue;
        if (*count == NESTED_CAP) return false;
        list[(*count)++] = j;
    }
    return true;
}
/* An implicit comprehension scope has no defaults, keyword defaults or
 * annotations: its MAKE_FUNCTION payload is the closure bit at most. The
 * creation site proof already found exactly one physical code load. */
static bool implicit_payload(py_source *s, const py_code *child)
{
    const py_code *parent = s->codes + child->parent;
    for (uint32_t pc = 0; pc + 2 < parent->norm.count; ++pc)
    {
        xxbyte_python_object value;
        if (!tick(s)) return false;
        if (parent->norm.ops[pc].raw.id != XXBYTE_PYTHON_ID_LOAD_CONST
            || xxbyte_python_object_child(s->file, parent->view.members[XXBYTE_PYTHON_CODE_CONSTS],
                parent->norm.ops[pc].raw_arg, &value) != XXBYTE_STATUS_OK || value != child->view.object) continue;
        const py_op *make = parent->norm.ops + pc + 2;
        return make->raw.id == XXBYTE_PYTHON_ID_MAKE_FUNCTION && !(make->raw_arg & ~8u)
            && ((make->raw_arg & 8u) != 0) == (child->view.metadata.free_count != 0);
    }
    return false;
}
bool py_legacy_comp65_prepare(py_source *s)
{
    if (s->root >= s->count || !legacy(s->codes + s->root)) return true;
    size_t list[NESTED_CAP], inner = 0;
    py_code *saved_codes = NULL;
    xxdecompiler_unit_code_result *saved_results = NULL;
    for (size_t i = 0; i < s->count; ++i)
    {
        py_code *c = s->codes + i;
        if (!tick(s)) return false;
        if (i == s->root || !eligible(s, c)) continue;
        py_code *parent = s->codes + c->parent;
        if (parent->state == 2 && !parent->print_declined && !(s->creation_retry && c->parent == s->root)) continue;
        if (!py_legacy_creation_site(s, c) || !py_legacy_site_qualname(s, c)) continue;
        if (c->parent != s->root && !py_legacy_site_qualname(s, parent)) continue;
        if (!implicit_payload(s, c)) continue;
        if (!nested(s, i, list, &inner)) continue;
        if (inner && !saved_codes)
        {
            saved_codes = (py_code *)xdc_arena_alloc(&s->arena, NESTED_CAP * sizeof(*saved_codes));
            saved_results = (xxdecompiler_unit_code_result *)xdc_arena_alloc(&s->arena, NESTED_CAP * sizeof(*saved_results));
            if (!saved_codes || !saved_results) return false;
        }
        py_expr *fn = py_new_expr(s, PE_FUNCTION), *iterator = py_new_expr(s, PE_ITERATOR), *empty = py_new_expr(s, PE_TUPLE);
        if (!fn || !iterator || !empty) return false;
        fn->code = i;
        iterator->a = empty;
        /* The failed function-body attempt is discarded, never promoted: the
         * comprehension proof starts from the original admitted instructions
         * and the saved state returns whenever it declines. */
        py_code saved = *c;
        xxdecompiler_unit_code_result saved_result = *c->result;
        for (size_t k = 0; k < inner; ++k)
        {
            saved_codes[k] = s->codes[list[k]];
            saved_results[k] = *s->codes[list[k]].result;
            reset(s->codes + list[k], true);
        }
        reset(c, false);
        py_expr *expr = py_comprehension_child(s, fn, iterator, 0);
        bool claimed = true;
        for (size_t k = 0; expr && k < inner; ++k)
            if (s->codes[list[k]].state != 2 || s->codes[list[k]].result->reason[0]) claimed = false;
        if (!expr || !claimed)
        {
            *c = saved;
            *c->result = saved_result;
            for (size_t k = 0; k < inner; ++k)
            {
                s->codes[list[k]] = saved_codes[k];
                *s->codes[list[k]].result = saved_results[k];
            }
            continue;
        }
        c->creation_expression = expr;
    }
    return true;
}
bool py_legacy_comp65_attribute_call(const py_code *c, const py_expr *call)
{
    if (!legacy(c) || !call || call->kind != PE_CALL || !call->a || call->a->kind != PE_ATTR
        || call->a->creation_op >= c->norm.count || call->creation_op >= c->norm.count) return false;
    const py_op *load = c->norm.ops + call->a->creation_op, *op = c->norm.ops + call->creation_op;
    if (load->id != XXBYTE_PYTHON_ID_LOAD_ATTR || (load->flags & PY_METHOD) || load->raw.id != XXBYTE_PYTHON_ID_LOAD_ATTR
        || call->creation_op <= call->a->creation_op) return false;
    if (op->raw.id == XXBYTE_PYTHON_ID_CALL_FUNCTION_KW || op->raw.id == XXBYTE_PYTHON_ID_CALL_FUNCTION_EX) return true;
    return c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && op->raw.id == XXBYTE_PYTHON_ID_CALL_FUNCTION;
}
const char *py_legacy_comp65_separator(py_source *s, const py_code *parent)
{
    if (!(parent->view.metadata.flags & 1u)) return ".";
    const char *name = py_text(s, parent->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (name && (py_comprehension_name(name) || !strcmp(name, "<genexpr>"))) return ".";
    return ".<locals>.";
}
/* 3.6-3.9 allocate a co_names / co_varnames slot at the first code
 * generation use, so a slot first used inside the unpack statement must be
 * newer than every slot used by the code before it, in store order. The
 * stores of a rotation are not reordered by the printed target list. */
static bool slot_order(py_source *s, py_code *c, uint32_t pc, unsigned stores)
{
    uint32_t names = c->view.metadata.name_count, fast = c->view.metadata.fast_count;
    if (names > 4096u || fast > 4096u) return false;
    uint8_t *seen_name = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)names + 1);
    uint8_t *seen_fast = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)fast + 1);
    if (!seen_name || !seen_fast) return false;
    memset(seen_name, 0, (size_t)names + 1);
    memset(seen_fast, 0, (size_t)fast + 1);
    int64_t top_name = -1, top_fast = (int64_t)c->view.metadata.argcount + c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4u) != 0) + ((c->view.metadata.flags & 8u) != 0) - 1;
    /* Parameters occupy the leading slots before any code is generated. */
    for (int64_t i = 0; i <= top_fast && i < (int64_t)fast; ++i) seen_fast[i] = 1;
    for (uint32_t i = 0; i < c->norm.count; ++i)
    {
        const py_op *p = c->norm.ops + i;
        if (!tick(s)) return false;
        bool name = p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_INDEX
            && p->raw.operands[0].kind == XXBYTE_INDEX_NAME && p->raw_arg < names;
        bool local = (p->raw.id == XXBYTE_PYTHON_ID_LOAD_FAST || p->raw.id == XXBYTE_PYTHON_ID_STORE_FAST
            || p->raw.id == XXBYTE_PYTHON_ID_DELETE_FAST) && p->raw_arg < fast;
        if (i >= pc)
        {
            if (name && !seen_name[p->raw_arg] && (int64_t)p->raw_arg <= top_name) return false;
            if (local && !seen_fast[p->raw_arg] && (int64_t)p->raw_arg <= top_fast) return false;
        }
        if (name) { seen_name[p->raw_arg] = 1; if ((int64_t)p->raw_arg > top_name) top_name = p->raw_arg; }
        if (local) { seen_fast[p->raw_arg] = 1; if ((int64_t)p->raw_arg > top_fast) top_fast = p->raw_arg; }
        if (i >= pc && (p->raw.id == XXBYTE_PYTHON_ID_STORE_FAST || p->raw.id == XXBYTE_PYTHON_ID_STORE_NAME
                || p->raw.id == XXBYTE_PYTHON_ID_STORE_GLOBAL || p->raw.id == XXBYTE_PYTHON_ID_STORE_DEREF
                || p->raw.id == XXBYTE_PYTHON_ID_STORE_ATTR || p->raw.id == XXBYTE_PYTHON_ID_STORE_SUBSCR)
            && !--stores) return true;
        if (i >= pc && (p->flags & (PY_JUMP | PY_COND | PY_STOP))) return false;
    }
    return false;
}
static unsigned width(uint64_t value)
{
    return (value > 0xffu) + (value > 0xffffu) + (value > 0xffffffu);
}
/* 3.6/3.7 retarget boolean-operator jumps in the peephole pass, but cannot
 * widen an instruction there. A nested and/or chain whose intermediate jump
 * is narrower than its final target then keeps JUMP_IF_*_OR_POP, so the
 * shared nested condition spelling is not proven for such a body. The new
 * rotation path does not expose bodies with that layout. */
static bool widening(py_source *s, const py_code *c)
{
    if (c->view.mode > XXBYTE_PYTHON_MODE(3, 7)) return false;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!tick(s)) return true;
        if (p->raw.id != XXBYTE_PYTHON_ID_POP_JUMP_IF_FALSE && p->raw.id != XXBYTE_PYTHON_ID_POP_JUMP_IF_TRUE
            && p->raw.id != XXBYTE_PYTHON_ID_JUMP_IF_FALSE_OR_POP && p->raw.id != XXBYTE_PYTHON_ID_JUMP_IF_TRUE_OR_POP) continue;
        if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return true;
        if (width((uint64_t)p->raw.operands[0].value) > width((uint64_t)p->offset)) return true;
    }
    return false;
}
/* CPython 3.6-3.9 rewrite "BUILD_TUPLE 3; UNPACK_SEQUENCE 3" (or BUILD_LIST)
 * of a three-value assignment into ROT_THREE; ROT_TWO. Snapshot the values
 * before the permutation, exactly like the two-value form, and let every
 * target store prove that it consumes the matching value. A display of
 * constants only is folded into one constant before that rewrite (3.6
 * peephole, 3.7+ AST optimizer), so it has no tuple spelling here. */
int py_legacy_comp65_rotation(py_source *s, py_code *c, const py_op *p, py_expr **stack, size_t top)
{
    if (!legacy(c) || p->id != XXBYTE_PYTHON_ID_ROT_THREE || p->raw.id != XXBYTE_PYTHON_ID_ROT_THREE
        || top != 3 || c->parallel_assignment || p < c->norm.ops) return 0;
    size_t pc = (size_t)(p - c->norm.ops);
    if (pc + 2 >= c->norm.count) return 0;
    const py_op *next = p + 1;
    if (next->raw.id != XXBYTE_PYTHON_ID_ROT_TWO || next->id != XXBYTE_PYTHON_ID_SWAP || next->arg != 2
        || (next->flags & (PY_JUMP | PY_COND | PY_STOP))
        || !py_shape_parallel_candidate(c, (uint32_t)pc + 2, (uint32_t)c->norm.count)) return 0;
    for (size_t i = 0; i < c->norm.count; ++i)
    {
        if (!tick(s)) return -1;
        if ((c->norm.ops[i].flags & (PY_JUMP | PY_COND)) && c->norm.ops[i].target == (uint32_t)pc + 1) return 0;
    }
    if (widening(s, c)) return 0;
    if (!slot_order(s, c, (uint32_t)pc + 2, 3))
    {
        py_reason(c->result, p, "legacy rotation stores do not follow first-use table order");
        return -1;
    }
    bool constants = true;
    for (size_t i = 0; i < 3; ++i)
        if (!stack[i] || stack[i]->kind != PE_CONST) constants = false;
    if (constants)
    {
        py_reason(c->result, p, "legacy three-value rotation of constants has no unfolded display spelling");
        return -1;
    }
    return py_shape_parallel_start(s, c, stack, 3) < 0 ? -1 : 1;
}
/* Only a ROT_TWO that feeds stores is the unpack rewrite. */
bool py_legacy_comp65_constant_pair(py_source *s, py_code *c, const py_op *p, const py_expr *a, const py_expr *b)
{
    if (!legacy(c) || !a || !b || p < c->norm.ops
        || p->raw.id != XXBYTE_PYTHON_ID_ROT_TWO) return false;
    uint32_t pc = (uint32_t)(p - c->norm.ops);
    if (pc + 1 >= c->norm.count || !py_shape_parallel_candidate(c, pc + 1, (uint32_t)c->norm.count)) return false;
    /* An augmented attribute or subscript store is no unpack rewrite. */
    const py_op *next = c->norm.ops + pc + 1;
    if (next->id == XXBYTE_PYTHON_ID_STORE_ATTR || next->id == XXBYTE_PYTHON_ID_STORE_SUBSCR
        || (pc + 2 < c->norm.count && next->id == XXBYTE_PYTHON_ID_SWAP
            && c->norm.ops[pc + 2].id == XXBYTE_PYTHON_ID_STORE_SUBSCR)) return false;
    if (a->kind == PE_CONST && b->kind == PE_CONST)
    {
        py_reason(c->result, p, "legacy two-value rotation of constants has no unfolded display spelling");
        return true;
    }
    if (pc > 0 && c->norm.ops[pc - 1].raw.id == XXBYTE_PYTHON_ID_ROT_THREE) return false;
    if (!slot_order(s, c, pc + 1, 2))
    {
        py_reason(c->result, p, "legacy rotation stores do not follow first-use table order");
        return true;
    }
    return false;
}
bool py_legacy_comp65_docstring(py_source *s, const py_code *c, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    if (!legacy(c) || !st || st->kind != PS_EXPR || st != c->first || !st->a || st->a->kind != PE_CONST
        || (c != s->codes + s->root && !c->class_body) || c->norm.count < 2) return false;
    if (xxbyte_python_object_info(s->file, st->a->object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR)
        return false;
    /* Find the first two real instructions; class bodies start with their
     * __module__/__qualname__ bindings, so the docstring follows them. */
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc + 1 < c->norm.count && pc < 8; ++pc)
    {
        if (ops[pc].raw.id != XXBYTE_PYTHON_ID_LOAD_CONST || ops[pc + 1].raw.id != XXBYTE_PYTHON_ID_STORE_NAME) continue;
        xxbyte_python_object value, name;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[pc].raw_arg, &value) != XXBYTE_STATUS_OK
            || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], ops[pc + 1].raw_arg, &name) != XXBYTE_STATUS_OK)
            return false;
        const char *text = py_text(s, name, true);
        if (text && !strcmp(text, "__doc__")) return value == st->a->object;
    }
    return false;
}
/* R6: 3.6 leaves the operand of a peephole fold in co_consts and appends the
 * result. True when slot is such an operand: of a rebuilt fold history, or of a
 * later slot that holds its negation, inversion or a tuple containing it. */
bool py_legacy_comp65_fold_operand(py_source *s, const py_code *c, uint32_t slot)
{
    if (py_fold36_active(s, c)) return !py_fold36_appended(s, c, slot);
    xxbyte_python_object v, w;
    xxbyte_python_object_desc dv, dw;
    uint32_t n = c->view.metadata.const_count;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &v) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, v, &dv) != XXBYTE_STATUS_OK) return false;
    for (uint32_t j = slot + 1; j < n; ++j)
    {
        if (!tick(s) || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &w) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, w, &dw) != XXBYTE_STATUS_OK) return false;
        if (dv.kind == dw.kind && (dv.kind == XXBYTE_PYTHON_OBJECT_INT || dv.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (dv.flags & dw.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && dv.int64_value > INT64_MIN
            && (dw.int64_value == -dv.int64_value || dw.int64_value == ~dv.int64_value)) return true;
        if (dv.kind == XXBYTE_PYTHON_OBJECT_FLOAT && dw.kind == dv.kind && dw.real_bits == (dv.real_bits ^ UINT64_C(0x8000000000000000)))
            return true;
        if (dw.kind != XXBYTE_PYTHON_OBJECT_TUPLE) continue;
        for (uint32_t i = 0; i < dw.count && i < 4096u; ++i)
        {
            xxbyte_python_object e;
            if (!tick(s) || xxbyte_python_object_child(s->file, w, i, &e) != XXBYTE_STATUS_OK) return false;
            if (py_legacy_constant_match(s, e, v)) return true;
        }
    }
    return false;
}
/* A recovered comprehension body reproduces only the constants it loads:
 * 3.7-3.9 fold before code generation. Any other slot is compiler or
 * optimizer history the printed source cannot recreate. */
bool py_legacy_comp65_pool(py_source *s, const py_code *c)
{
    if (!legacy(c) && c->view.mode != XXBYTE_PYTHON_MODE(3, 10)) return true;
    uint32_t n = c->view.metadata.const_count;
    if (!n) return true;
    if (n > 4096u) return false;
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, n);
    if (!seen) return false;
    memset(seen, 0, n);
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!tick(s)) return false;
        const py_op *p = c->norm.ops + pc;
        if (p->raw.id == XXBYTE_PYTHON_ID_LOAD_CONST && p->raw_arg < n) seen[p->raw_arg] = 1;
    }
    /* 3.6 peephole folds append their result after the operands, which can
     * stay behind unloaded. Only an unloaded slot after every loaded slot is
     * certainly no such operand there. */
    uint32_t first = 0;
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
        for (uint32_t slot = 0; slot < n; ++slot)
            if (seen[slot]) first = slot + 1;
    /* R6: an unloaded slot below the last loaded one must be the operand of
     * a 3.6 fold: of a rebuilt fold history (fold36.c), or of a later unary
     * or tuple fold result. Any other slot is history the source cannot
     * recreate (an edited load of another slot left it behind). */
    for (uint32_t slot = 0; slot < n; ++slot)
        if (!seen[slot] && (slot >= first || !py_legacy_comp65_fold_operand(s, c, slot)))
        {
            py_reason(c->result, NULL, "legacy comprehension constant slot is not loaded by its recovered body");
            return false;
        }
    return true;
}
/* 3.6-3.9 drop a constant expression statement during code generation. Only
 * the proven module/class docstring (and the f-string spelling the printer
 * uses for a function's first statement) has a statement spelling. */
bool py_legacy_comp65_expression(py_source *s, py_code *c, const py_stmt *st)
{
    if (!legacy(c) || !st || st->kind != PS_EXPR || !st->a || st->a->kind != PE_CONST) return true;
    if (st == c->first && py_legacy_comp65_docstring(s, c, st)) return true;
    py_reason(c->result, NULL, "legacy constant expression statement has no compiler statement spelling");
    return false;
}
