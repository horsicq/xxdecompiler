/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_handlers.h"
#include "xxdecompiler_python_legacy_cleanup.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_legacy_protected.h"
#include "xxdecompiler_python_legacy_exits56.h"
#include "xxdecompiler_python_legacy_comp65.h"
#include "xxdecompiler_python_k82.h" /* K82 */
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
/* Before 3.8 RETURN_VALUE unwinds the active exception-handler block itself.
 * Its three saved slots are not ordinary pending expressions. The block-state
 * solver records the exact active handler and depth at this return; the typed
 * solver must independently retain an entire saved triple, never part of one. */
bool py_legacy_handler_return(const xxbyte_python_code_view *v, const py_norm *n, uint32_t pc,
    const py_value *values, size_t count)
{
    if (v->mode < PY(6) || v->mode > PY(7) || py_legacy_cleanup_erased(n) || pc >= n->count || n->ops[pc].restore_target == PY_NO_INDEX) return false;
    bool saved = false;
    for (size_t i = 0; i < count;)
    {
        if (values[i].type == PY_ITERATOR && values[i].effect < n->count && n->ops[values[i].effect].id == OP(GET_ITER)) { ++i; continue; }
        if (count - i < 3 || values[i].type != PY_EXCEPTION_SAVED || values[i + 1].type != PY_EXCEPTION_SAVED
            || values[i + 2].type != PY_EXCEPTION_SAVED || values[i].effect != values[i + 1].effect
            || values[i].effect != values[i + 2].effect) return false;
        saved = true;
        i += 3;
    }
    return saved;
}
bool py_legacy_handler_terminal_try(const py_code *c, uint32_t setup, uint32_t dispatch)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(10) || dispatch <= setup + 1
        || dispatch >= c->norm.count) return false;
    const py_op *handler = c->norm.ops + dispatch;
    bool header = (handler->id == OP(COPY) && handler->arg == 1) || handler->id == OP(POP_TOP);
    bool setup_ok = c->view.mode <= PY(7) ? c->norm.ops[setup].raw.id == OP(SETUP_EXCEPT)
        : c->norm.ops[setup].raw.id == OP(SETUP_FINALLY);
    return setup_ok && header
        && (c->norm.ops[dispatch - 1].id == OP(RETURN_VALUE) || c->norm.ops[dispatch - 1].id == OP(RAISE_VARARGS)
            || ((c->norm.ops[dispatch - 1].flags & (PY_JUMP | PY_COND)) == PY_JUMP
                && c->norm.ops[dispatch - 1].target < dispatch));
}
/* 3.6/3.7: the outer try's protected body is a terminal inner try/finally
 * whose final suite is empty. The inner block never sends a POP_BLOCK on
 * its normal path; behind the inner END_FINALLY the compiler still emits
 * the outer normal POP_BLOCK; JUMP_FORWARD epilogue, followed by the outer
 * handler. Accept that exact pair as the protected boundary. */
bool py_legacy_terminal_finally_try(const py_code *c, uint32_t setup, uint32_t dispatch, uint32_t *stop)
{
    const py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || dispatch < 5 || dispatch >= n->count
        || n->ops[setup].raw.id != OP(SETUP_EXCEPT) || *stop != dispatch) return false;
    const py_op *pop = n->ops + dispatch - 2, *jump = n->ops + dispatch - 1, *end = n->ops + dispatch - 3;
    if (pop->id != OP(POP_BLOCK) || jump->raw.id != OP(JUMP_FORWARD)
        || (jump->flags & (PY_JUMP | PY_COND)) != PY_JUMP || jump->target <= dispatch
        || end->id != OP(RERAISE) || end->arg || end->raw.id != OP(END_FINALLY)) return false;
    bool inner = false;
    for (uint32_t j = setup + 1; j + 1 < dispatch - 3; ++j)
        if (n->ops[j].raw.id == OP(SETUP_FINALLY) && n->ops[j].target == dispatch - 3) inner = true;
    if (!inner) return false;
    *stop = dispatch - 2;
    return true;
}

/* The legacy compiler appends its implicit None exit after a terminal try.
 * The exact preceding reraiser must be a live, validated handler unwind.
 * No arbitrary unreachable user instruction or constant may be discarded. */
bool py_legacy_handler_dead_tail(py_source *s, py_code *c, const py_cfg *g)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || py_legacy_cleanup_erased(&c->norm) || !g->exception_count || c->norm.count < 3) return true;
    uint32_t pc = (uint32_t)c->norm.count - 2;
    const py_op *before = c->norm.ops + pc - 1, *p = c->norm.ops + pc;
    if (g->flow_reachable[g->block_at[pc]] || !g->flow_reachable[g->block_at[pc - 1]]
        || before->id != OP(RERAISE) || before->arg || before->restore_target == PY_NO_INDEX
        || p->id != OP(LOAD_CONST) || c->norm.ops[pc + 1].id != OP(RETURN_VALUE)) return true;
    uint32_t dispatch = before->restore_target;
    if (dispatch >= c->norm.count || (c->norm.ops[dispatch].id != OP(POP_TOP)
            && !(c->norm.ops[dispatch].id == OP(COPY) && c->norm.ops[dispatch].arg == 1))) return true;
    if (!s->work) return false;
    --s->work;
    xxbyte_python_object o;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], p->arg, &o) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return true;
    c->norm.ops[pc].flags |= PY_LEGACY_DEAD;
    c->norm.ops[pc + 1].flags |= PY_LEGACY_DEAD;
    return true;
}

/* Keyword-name/key tuples are emitted directly by the call/map compiler.
 * They are not folded source tuple displays and introduce no erased operand
 * evaluation peak. The existing call/map and pool proofs still consume them. */
bool py_legacy_handler_literal_protocol(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    if (py_legacy_cleanup_erased(&c->norm) || pc + 1 >= c->norm.count || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > 255) return false;
    const py_op *next = c->norm.ops + pc + 1;
    bool call = next->raw.id == OP(CALL_FUNCTION_KW);
    if (!call && next->id != OP(BUILD_CONST_KEY_MAP)) return false;
    if (call ? d.count > next->raw_arg : d.count != next->arg) return false;
    const char *names[255];
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object key;
        xxbyte_python_object_desc k;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, object, i, &key) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, key, &k) != XXBYTE_STATUS_OK || k.kind != XXBYTE_PYTHON_OBJECT_STR) return false;
        if (call)
        {
            names[i] = py_text(s, key, true);
            if (!names[i]) return false;
            for (uint32_t j = 0; j < i; ++j)
            {
                size_t charge = strlen(names[i]) + strlen(names[j]) + 1;
                if (s->work < charge) return false;
                s->work -= charge;
                if (!strcmp(names[i], names[j])) return false;
            }
        }
    }
    py_legacy_cleanup_note_extended(&c->norm);
    return true;
}

/* 3.6 folds tuple displays after computing compiler stacksize. Replay both
 * their erased evaluation peaks and the raw protected-block compiler graph.
 * Bound the entire replay to a small forward graph and charge it against
 * the unit work budget. Each invocation uses the current pool and vector. */
bool py_legacy_handler_tuple_stack(py_source *s, py_code *c, uint32_t pc, xxbyte_python_object value)
{
    xxbyte_python_object_desc d;
    py_norm *n = &c->norm;
    if (c->view.mode != PY(6) || py_legacy_cleanup_erased(n) || !n->legacy_literal_peaks || n->count > 120 || pc >= n->count
        || xxbyte_python_object_info(s->file, value, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > 64) return false;
    for (uint32_t i = 0; i < d.count; ++i)
    {
        xxbyte_python_object child;
        xxbyte_python_object_desc v;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, value, i, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &v) != XXBYTE_STATUS_OK
            || v.kind == XXBYTE_PYTHON_OBJECT_TUPLE || v.kind == XXBYTE_PYTHON_OBJECT_FROZENSET
            || v.kind == XXBYTE_PYTHON_OBJECT_CODE) return false;
    }
    size_t charge = n->count * n->count;
    if (s->work < charge) return false;
    s->work -= charge;
    xdc_arena scratch;
    xdc_arena_init(&scratch, 4u * 1024u * 1024u);
    bool ok = py_legacy_literal_handler_stacksize(&c->view, n, &scratch);
    xdc_arena_free(&scratch);
    if (ok) py_legacy_cleanup_note_extended(n);
    return ok;
}

/* A validated exception entry's DUP_TOP copies its dispatched type. It is
 * not an assignment-chain spelling. The exact handler parser still owns
 * matching, triple consumption and the handler suite before publication. */
bool py_legacy_handler_header_copy(py_source *s, const py_code *c, uint32_t pc)
{
    const py_norm *n = &c->norm;
    if (c->view.mode < PY(6) || c->view.mode > PY(7) || pc >= n->count
        || n->ops[pc].id != OP(COPY) || n->ops[pc].arg != 1 || n->ops[pc].raw.id != OP(DUP_TOP)) return false;
    for (uint32_t i = 0; i < pc; ++i)
    {
        if (!s->work) { py_reason(c->result, NULL, "legacy handler header provenance work limit"); return false; }
        --s->work;
        if (n->ops[i].raw.id == OP(SETUP_EXCEPT) && n->ops[i].target == pc && (n->ops[i].flags & PY_SETUP)) return true;
    }
    return false;
}

static int constant_expression(py_source *s, const py_expr *e, unsigned depth)
{
    if (!e) return 1;
    if (depth > 64 || !s->work) return -1;
    --s->work;
    if (e->kind == PE_CONST) return 1;
    if (e->kind != PE_UNARY && e->kind != PE_BINARY && e->kind != PE_SUB && e->kind != PE_SLICE
        && e->kind != PE_TUPLE && e->kind != PE_STRING && e->kind != PE_BOOL && e->kind != PE_CONDITIONAL) return 0;
    int a = constant_expression(s, e->a, depth + 1), b = constant_expression(s, e->b, depth + 1),
        c = constant_expression(s, e->c, depth + 1);
    if (a < 0 || b < 0 || c < 0) return -1;
    if (!a || !b || !c) return 0;
    for (size_t i = 0; i < e->count; ++i)
    {
        if (!s->work || !e->items) return -1;
        --s->work;
        int item = constant_expression(s, e->items[i], depth + 1);
        if (item != 1) return item;
    }
    return 1;
}
/* The compiler leaves a constant division/modulo by a numeric zero as a
 * runtime operation because folding it would raise. Such a statement is not
 * erased like other constant expression statements. */
static bool division_by_zero(py_source *s, const py_expr *e)
{
    if (!e || e->kind != PE_BINARY || (e->arg != 2 && e->arg != 6 && e->arg != 11)
        || !e->b || e->b->kind != PE_CONST) return false;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, e->b->object, &d) != XXBYTE_STATUS_OK) return false;
    if (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == 0;
    if (d.kind == XXBYTE_PYTHON_OBJECT_FLOAT || d.kind == XXBYTE_PYTHON_OBJECT_FLOAT_TEXT)
        return (d.flags & XXBYTE_PYTHON_OBJECT_HAS_FLOAT) && d.real == 0.0;
    return false;
}
static bool spelling(py_source *s, py_code *c, const py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (c->view.mode <= PY(7) && e->kind == PE_WALRUS)
    {
        py_reason(c->result, NULL, "legacy protected assignment context has no release-compatible unit spelling");
        return false;
    }
    if (e->kind == PE_UNARY && e->text && !strcmp(e->text, "not ") && e->a && e->a->kind == PE_COMPARE
        && e->a->text && (!strcmp(e->a->text, "is") || !strcmp(e->a->text, "is not")
            || !strcmp(e->a->text, "in") || !strcmp(e->a->text, "not in")))
    {
        py_reason(c->result, NULL, "legacy protected comparison negation would change the raw comparison operand");
        return false;
    }
    if (!spelling(s, c, e->a, depth + 1) || !spelling(s, c, e->b, depth + 1)
        || !spelling(s, c, e->c, depth + 1) || !spelling(s, c, e->type_params, depth + 1)) return false;
    for (size_t i = 0; i < e->count; ++i)
    {
        if (!s->work || !e->items) return false;
        --s->work;
        if (!spelling(s, c, e->items[i], depth + 1)) return false;
    }
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!spelling(s, c, cl->target, depth + 1) || !spelling(s, c, cl->value, depth + 1)) return false;
    }
    return true;
}
static bool statements(py_source *s, py_code *c, const py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (!spelling(s, c, st->a, 0) || !spelling(s, c, st->b, 0) || !spelling(s, c, st->c, 0)) return false;
        if (st->kind == PS_EXPR && !(st == c->first && py_legacy_comp65_docstring(s, c, st))
            && constant_expression(s, st->a, 0) != 0 && !division_by_zero(s, st->a))
        {
            py_reason(c->result, NULL, "legacy protected constant expression has unproven compiler statement spelling");
            return false;
        }
        if (!statements(s, c, st->body, depth + 1) || !statements(s, c, st->orelse, depth + 1)
            || !statements(s, c, st->finalbody, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
            if (!spelling(s, c, h->type, 0) || !spelling(s, c, h->name, 0)
                || !statements(s, c, h->body, depth + 1)) return false;
    }
    return true;
}
bool py_legacy_handler_statements(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    if (!py_legacy_protected_statements(s, c)) return false;
    if (!py_k82_constant_whiles(s, c)) return false; /* K82 */
    if (!py_legacy_exits56_finish(s, c)) return false;
    bool extended = py_legacy_cleanup_regions(&c->norm) || py_legacy_cleanup_extended(&c->norm);
    for (uint32_t pc = 0; !extended && pc < c->norm.count; ++pc)
    {
        if (!s->work) return false;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        extended = (c->view.mode <= PY(7) && p->id == OP(RETURN_VALUE) && p->restore_target != PY_NO_INDEX)
            || (c->exception_count && (p->flags & PY_LEGACY_DEAD));
    }
    if (!extended) return true;
    if (spelling(s, c, c->return_value, 0) && statements(s, c, c->first, 0)) return true;
    py_reason(c->result, NULL, "legacy protected statement proof work/depth limit");
    return false;
}

/* The folded scalar tuple's erased evaluation belongs to the compiler graph,
 * rather than the runtime saved-exception triple. Keep both models exact.
 * The width pass has already bounded the unfolded stream below 255 bytes. */
/* I14: the shapes the literal-aware replay below models (small 3.6 forward
 * code with literal peaks); outside them it proves nothing either way. */
bool py_legacy_literal_handler_modelled(const xxbyte_python_code_view *v, const py_norm *n)
{
    if (v->mode != PY(6) || !n->legacy_literal_peaks || n->count > 120 || v->metadata.const_count > 255
        || v->metadata.flags & (0x20u | 0x80u | 0x200u)) return false;
    for (uint32_t i = 0; i < n->count; ++i)
        if (n->ops[i].raw.size != 2 || n->ops[i].raw.id == OP(SETUP_LOOP)
            || ((n->ops[i].flags & PY_JUMP) && n->ops[i].target <= i)) return false;
    return true;
}

bool py_legacy_literal_handler_stacksize(const xxbyte_python_code_view *v, const py_norm *n, xdc_arena *arena)
{
    if (!py_legacy_literal_handler_modelled(v, n)) return false;
    py_norm replay = *n;
    replay.legacy_handler_literal_replay = true;
    return py_legacy_handler_stacksize(v, &replay, arena);
}
