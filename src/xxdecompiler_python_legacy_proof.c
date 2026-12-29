/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_k92.h" /* K92 */
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_history55.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_k77.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)

/* Old compilers spell assert with LOAD_GLOBAL even in class/module scopes.
 * Only the single-test protocol is admitted here. Shared condition edges need
 * a separate compiler-shape proof, rather than a logically equivalent if. */
bool py_legacy_proof_prepare(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    py_norm *n = &c->norm;
    for (uint32_t i = 0; i < n->count; ++i)
    {
        if (!s->work) goto limit;
        --s->work;
        py_op *p = n->ops + i;

        if (c->view.mode == PY(6) && p->raw.id == OP(JUMP_IF_FALSE_OR_POP)
            && p->target < n->count && n->count - p->target > 1u && n->ops[p->target].raw.id == OP(POP_JUMP_IF_TRUE)
            && n->ops[p->target + 1u].raw.id == OP(LOAD_GLOBAL))
        {
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES],
                    n->ops[p->target + 1u].arg, &object) != XXBYTE_STATUS_OK) return false;
            const char *name = py_text(s, object, false);
            if (!name) return false;
            if (!strcmp(name, "AssertionError"))
            {
                py_reason(c->result, p, "3.6 assertion retains a value-preserving conditional jump");
                return false;
            }
        }
        /* Mixed-polarity edges to one target are ordinary and/or nesting.
         * The one release that spells a not differently there (3.6) is
         * checked on the recovered tree by py_legacy_proof_not. */
        /* Legacy assertions have one protocol owner: the incoming-edge
         * check and statement lifting in legacy_protocols/legacy_assert.
         * Do not relabel a shared condition here before that proof runs. */
    }
    return true;
limit:
    py_reason(c->result, NULL, "legacy source proof work limit");
    return false;
}

static bool terminal(py_source *s, const py_stmt *st, unsigned depth)
{
    if (!st || depth > 64) return false;
    while (st->next) { if (!s->work) return false; --s->work; st = st->next; }
    if (st->kind == PS_RETURN || st->kind == PS_RAISE) return true;
    return st->kind == PS_IF && terminal(s, st->body, depth + 1) && terminal(s, st->orelse, depth + 1);
}

static bool suites(py_source *s, py_code *c, py_stmt *first, bool loop, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_TRY && st->orelse)
        {
            bool exits = st->handlers != NULL;
            for (py_handler *h = st->handlers; h; h = h->next)
                exits &= terminal(s, h->body, depth + 1);
            py_stmt *tail = st->orelse;
            while (tail->next) { if (!s->work) return false; --s->work; tail = tail->next; }
            if (exits && !st->next && !st->finalbody && tail->kind == PS_RETURN && c->norm.count
                && c->norm.ops[c->norm.count - 1].id == OP(RETURN_VALUE)
                && c->owners[c->norm.count - 1] == tail->identity)
            {
                /* The physical final return belongs to the continuation.
                 * Leaving it in an else would add another implicit exit. */
                st->next = st->orelse;
                st->orelse = NULL;
            }
            /* A nonterminal handler retains its explicit else boundary. */
        }
        bool body_loop = loop || st->kind == PS_FOR || st->kind == PS_WHILE;
        if (!suites(s, c, st->body, body_loop, depth + 1)
            || !suites(s, c, st->orelse, loop, depth + 1)
            || !suites(s, c, st->finalbody, loop, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!suites(s, c, h->body, loop, depth + 1)) return false;
    }
    return true;
}

bool py_legacy_proof_finish(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9)) return true;
    if (!py_legacy_test_names(s, c)) return false;
    for (size_t i = 0; i < c->norm.count; ++i)
    {
        if (!s->work) goto limit;
        --s->work;
        const py_op *p = c->norm.ops + i;
        if (!c->exception_count && p->raw.id == OP(CONTINUE_LOOP))
        {
            py_reason(c->result, p, "legacy CONTINUE_LOOP outside protected code has no compiler spelling");
            return false;
        }
        if (i + 2 >= c->norm.count) continue;
        if (p->raw.id == OP(JUMP_FORWARD) && p->target < c->norm.count
            && c->norm.ops[p->target].raw.id == OP(JUMP_ABSOLUTE) && c->norm.ops[p->target].target <= i
            && c->norm.ops[p->target].raw_arg <= 255u)
        {
            py_reason(c->result, p, "legacy forward loop-latch edge has unproven continue spelling");
            return false;
        }
        if (c->norm.ops[i].id == OP(POP_EXCEPT) && c->norm.ops[i + 1].id == OP(LOAD_CONST)
            && c->norm.ops[i + 2].id == OP(RETURN_VALUE) && c->owners[i + 2] == PY_NO_INDEX)
        {
            py_reason(c->result, c->norm.ops + i, "legacy factored handler return retains a distinct RETURN_VALUE");
            return false;
        }
    }
    if (suites(s, c, c->first, false, 0))
    {
        c->last = NULL;
        for (py_stmt *st = c->first; st; st = st->next)
        { if (!s->work) goto limit; --s->work; c->last = st; }
        return true;
    }
limit:
    py_reason(c->result, NULL, "legacy source proof recursion/work limit");
    return false;
}

/* CPython 3.6 has no jump compiler for Boolean tests. An operand "not x" of
 * and/or is evaluated as a value: its UNARY_NOT survives the peephole pass
 * (the following jump is rewritten later, or starts another block). Only a
 * whole test "not x" becomes the inverted jump. A recovered not that stands
 * for jump polarity inside an and/or therefore has no 3.6 spelling there;
 * nested if statements have exactly those jumps. */
static bool real_not(py_source *s, const py_code *c, const py_expr *e, bool *limit)
{
    for (size_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) { *limit = true; return false; }
        --s->work;
        if (c->norm.ops[pc].id == OP(UNARY_NOT) && c->owners[pc] == e->identity) return true;
    }
    return false;
}
static bool is_not(const py_expr *e)
{
    return e && e->kind == PE_UNARY && e->text && !strcmp(e->text, "not ");
}
static bool is_chain(const py_expr *e, const char *word)
{
    return e && e->kind == PE_BOOL && !(e->flags & 16) && e->text && !strcmp(e->text, word);
}
/* 1 when the expression contains a jump-level not below and/or. */
static int jump_not(py_source *s, const py_code *c, const py_expr *e, bool operand, unsigned depth)
{
    bool limit = false;
    if (!e) return 0;
    if (depth > 64 || !s->work) return -1;
    --s->work;
    /* Child filters belong to their child's instruction ownership table.
     * Only the outer iterable is evaluated in this scope. */
    if (e->kind == PE_GENEXPR) return jump_not(s, c, e->b, false, depth + 1);
    if (e->kind == PE_COMPREHENSION && (e->flags & 1))
        return e->clauses ? jump_not(s, c, e->clauses->value, false, depth + 1) : 0;
    bool invertible = is_not(e) && e->a && e->a->kind == PE_COMPARE && e->a->text
        && (!strcmp(e->a->text, "is") || !strcmp(e->a->text, "is not")
            || !strcmp(e->a->text, "in") || !strcmp(e->a->text, "not in"));
    if (operand && is_not(e) && !invertible && !real_not(s, c, e, &limit)) return limit ? -1 : 1;
    bool chain = e->kind == PE_BOOL && !(e->flags & 16);
    const py_expr *parts[4] = {e->a, e->b, e->c, e->type_params};
    for (size_t i = 0; i < 4; ++i)
    {
        int found = jump_not(s, c, parts[i], chain && i < 2, depth + 1);
        if (found) return found;
    }
    for (size_t i = 0; i < e->count && e->items; ++i)
    {
        int found = jump_not(s, c, e->items[i], false, depth + 1);
        if (found) return found;
    }
    for (const py_comp_clause *cl = e->clauses; cl; cl = cl->next)
    {
        int found = jump_not(s, c, cl->target, false, depth + 1);
        if (!found) found = jump_not(s, c, cl->value, false, depth + 1);
        if (found) return found;
    }
    return 0;
}
static bool not_suite(py_source *s, py_code *c, py_stmt *first, unsigned depth)
{
    if (depth > 64) return false;
    for (py_stmt *st = first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        /* K40: the reverse case. A whole test "not x" never keeps UNARY_NOT:
         * the peephole pass folds it into the jump. An instruction that
         * survived proves the not is the last and-operand of the enclosing
         * test (its jump starts another block):
         * if a: if not b: body  ->  if a and not b: body. Anything else that
         * would print a whole-test value-level not has no 3.6 spelling. */
        if (st->kind == PS_IF || st->kind == PS_WHILE)
        {
            bool limit = false, ran = true;
            for (size_t i = 0; i < c->view.line_table_size; i += 2)
            {
                if (!s->work) return false;
                --s->work;
                if (c->view.line_table[i] == 255) ran = false;
            }
            while (ran && st->kind == PS_IF && !st->orelse && st->body && !st->body->next && st->body->kind == PS_IF
                && !st->body->orelse && is_not(st->body->a) && real_not(s, c, st->body->a, &limit))
            {
                py_expr *both = py_new_expr(s, PE_BOOL);
                if (!both) return false;
                both->a = st->a;
                both->b = st->body->a;
                both->text = "and";
                both->first_op = st->a ? st->a->first_op : PY_NO_INDEX;
                st->a = both;
                st->body = st->body->body;
            }
            if (limit) return false;
            if (ran && is_not(st->a) && real_not(s, c, st->a, &limit))
            {
                py_reason(c->result, NULL, "3.6 whole-test not keeps a value-level UNARY_NOT that its peephole pass folds into the jump");
                return false;
            }
            if (limit) return false;
        }
        /* if a and not b: body  ->  if a: if not b: body (no else to move). */
        while (st->kind == PS_IF && !st->orelse && st->body && is_chain(st->a, "and"))
        {
            int found = jump_not(s, c, st->a, false, 0);
            if (found < 0) return false;
            if (!found) break;
            py_code part = *c;
            part.first = part.last = NULL;
            py_stmt *inner = py_add_stmt(s, &part, PS_IF, st->a->b, NULL);
            if (!inner) return false;
            inner->body = st->body;
            st->body = inner;
            st->a = st->a->a;
        }
        py_expr *tests[3] = {st->a, st->b, st->c};
        for (size_t i = 0; i < 3; ++i)
        {
            int found = jump_not(s, c, tests[i], false, 0);
            if (found < 0) return false;
            if (found)
            {
                py_reason(c->result, NULL, "3.6 Boolean test needs a jump-level not that its compiler evaluates as a value");
                return false;
            }
        }
        if (!not_suite(s, c, st->body, depth + 1) || !not_suite(s, c, st->orelse, depth + 1)
            || !not_suite(s, c, st->finalbody, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
        {
            int found = jump_not(s, c, h->type, false, 0);
            if (found) { if (found > 0) py_reason(c->result, NULL, "3.6 Boolean test needs a jump-level not that its compiler evaluates as a value"); return false; }
            if (!not_suite(s, c, h->body, depth + 1)) return false;
        }
    }
    return true;
}
bool py_legacy_proof_not(py_source *s, py_code *c)
{
    if (c->view.mode != PY(6)) return true;
    if (!py_k77_not_owned(s, c)) return false; /* K77 */
    int found = jump_not(s, c, c->return_value, false, 0);
    if (found > 0) py_reason(c->result, NULL, "3.6 Boolean test needs a jump-level not that its compiler evaluates as a value");
    if (!found && not_suite(s, c, c->first, 0))
    {
        c->last = NULL;
        for (py_stmt *st = c->first; st; st = st->next)
        { if (!s->work) break; --s->work; c->last = st; }
        if (s->work) return true;
    }
    if (!c->result->reason[0]) py_reason(c->result, NULL, "legacy source proof recursion/work limit");
    return false;
}

/* The 3.6-3.9 peephole pass is skipped for a code object whose line table
 * holds a 255 byte. A recovered statement is printed on one line: when it
 * spans 255 or more code bytes the emitted table gets such a byte although
 * the original (multi-line) statement had none. A default-argument tuple of
 * constants is folded by that pass only, so the recompiled function would
 * build it at run time. Refuse that combination. */
static uint32_t line_first(const py_expr *e)
{
    return e ? e->first_op : PY_NO_INDEX;
}
static bool display_marks(py_source *s, const py_code *c, const py_expr *e, uint8_t *marks, unsigned depth)
{
    if (!e) return true;
    if (depth > 64 || !s->work) return false;
    --s->work;
    if (e->kind == PE_GENEXPR || (e->kind == PE_COMPREHENSION && (e->flags & 1))) return true;
    bool split = c->view.mode < PY(9) && e->kind == PE_SET && e->count >= 64;
    for (size_t i = 0; i < e->count && e->items; ++i)
    {
        if (split && e->items[i] && e->items[i]->first_op < c->norm.count) marks[e->items[i]->first_op] = 1;
        if (!display_marks(s, c, e->items[i], marks, depth + 1)) return false;
    }
    return display_marks(s, c, e->a, marks, depth + 1) && display_marks(s, c, e->b, marks, depth + 1)
        && display_marks(s, c, e->c, marks, depth + 1);
}
static bool line_marks(py_source *s, const py_code *c, const py_stmt *first, uint8_t *marks, unsigned depth)
{
    if (depth > 64) return false;
    for (const py_stmt *st = first; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        uint32_t at = line_first(st->a);
        if (line_first(st->b) < at) at = line_first(st->b);
        if (line_first(st->c) < at) at = line_first(st->c);
        if (at < c->norm.count) marks[at] = 1;
        if (!display_marks(s, c, st->a, marks, 0) || !display_marks(s, c, st->b, marks, 0)
            || !display_marks(s, c, st->c, marks, 0)) return false;
        if (!line_marks(s, c, st->body, marks, depth + 1) || !line_marks(s, c, st->orelse, marks, depth + 1)
            || !line_marks(s, c, st->finalbody, marks, depth + 1)) return false;
        for (const py_handler *h = st->handlers; h; h = h->next)
        {
            if (line_first(h->type) < c->norm.count) marks[line_first(h->type)] = 1;
            if (!line_marks(s, c, h->body, marks, depth + 1)) return false;
        }
    }
    return true;
}
bool py_legacy_proof_lines(py_source *s, py_code *c)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !c->norm.count) return true;
    const py_op *ops = c->norm.ops;
    if (!py_k92_loop_exits(s, c)) return false; /* K92 */
    bool test_history = py_legacy_test_lines_used(c);
    if (!py_history55_line_admission(s, c)) return false;
    for (size_t i = 0; i < c->view.line_table_size; i += 2)
    {
        if (!s->work) goto limit;
        --s->work;
        if (c->view.line_table[i] == 255 && !test_history) return true; /* The original was compiled without the pass. */
    }
    bool folded = false;
    for (size_t pc = 2; pc < c->norm.count && !folded; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        if (ops[pc].raw.id != OP(MAKE_FUNCTION) || !(ops[pc].raw_arg & 1)) continue;
        size_t at = pc - 2; /* code object, then the qualified name */
        if (ops[pc].raw_arg & 8)
        {
            if (!at || ops[at - 1].raw.id != OP(BUILD_TUPLE) || ops[at - 1].raw_arg >= at) { folded = true; break; }
            at -= ops[at - 1].raw_arg + 1u;
        }
        if ((ops[pc].raw_arg & 6) || !at) { folded = true; break; } /* Other operands in between: not located, assume folded. */
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (ops[at - 1].raw.id != OP(LOAD_CONST)) continue; /* Defaults built at run time. */
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], ops[at - 1].raw_arg, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        folded = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE;
    }
    /* K40: a rebuilt 3.6 scalar fold history needs the same pass. */
    bool history = py_fold36_active(s, c) || py_history55_literal_lines(c);
    bool k92_threaded = py_k92_threaded_backward(c); /* K92 */
    if (!folded && !history && !test_history && !k92_threaded) return true;
    uint8_t *marks = (uint8_t *)xdc_arena_alloc(&s->arena, c->norm.count);
    if (!marks) goto limit;
    memset(marks, 0, c->norm.count);
    marks[0] = 1;
    if (!line_marks(s, c, c->first, marks, 0)) goto limit;
    uint32_t previous = ops[0].offset;
    uint64_t unfolded = py_history55_extra(s, c, 0);
    uint64_t expanded = c->view.metadata.code_size + unfolded;
    for (size_t pc = 1; pc <= c->norm.count; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        if (pc < c->norm.count && !marks[pc])
        {
            uint32_t extra = py_history55_extra(s, c, (uint32_t)pc);
            unfolded += extra;
            expanded += extra;
            continue;
        }
        /* The last line ends with the code; only a fold history measures it. */
        if (pc == c->norm.count && !history) break;
        uint32_t offset = pc < c->norm.count ? ops[pc].offset : ops[pc - 1].offset + 2u;
        if (offset >= previous && offset - previous + unfolded >= 255u)
        {
            py_reason(c->result, ops + (pc < c->norm.count ? pc : pc - 1), test_history
                ? "legacy recovered test would add a 255 line-table byte and disable its peephole proof"
                : c->view.mode == PY(7) && py_history55_literal_lines(c)
                ? "legacy protected literal source line would disable the jump peephole proof"
                : k92_threaded && !folded && !history /* K92 */
                ? "legacy single-line statement would add a 255 line-table byte and undo peephole jump threading"
                : history && !folded
                ? "legacy single-line statement would add a 255 line-table byte and undo peephole constant folding"
                : "legacy single-line statement would add a 255 line-table byte and undo peephole-folded defaults");
            return false;
        }
        if (pc == c->norm.count) break;
        previous = offset;
        unfolded = py_history55_extra(s, c, (uint32_t)pc);
        expanded += unfolded;
    }
    /* The pass also skips an oversized compiler unit. Short source lines do
     * not prove that the sum of erased literal loads remains below it. */
    if (expanded > 32700u)
    {
        py_reason(c->result, NULL, "legacy expanded compiler unit exceeds the peephole byte limit");
        return false;
    }
    return true;
limit:
    py_reason(c->result, NULL, "legacy source proof recursion/work limit");
    return false;
}

/* A long single-line set can introduce an address delta 255 in co_lnotab.
 * 3.6-3.8 then abandon peephole folding for the entire scope, including
 * otherwise unrelated function-default tuples. Keep large displays split
 * into bounded source lines. 64 four-byte constant loads already span 256
 * bytes. This changes presentation only, not the set's evaluation order. */
int py_legacy_proof_collection(py_source *s, xdc_writer *w, py_expr *e, unsigned depth)
{
    if (s->codes[s->current_code].view.mode >= PY(9) || e->kind != PE_SET || e->count < 64 || s->legacy_fexpr)
        return 0;
    const xxbyte_python_code_view *view = &s->codes[s->current_code].view;
    /* Preserve deliberately unoptimized inputs too. An original extended
     * address delta already disables folding; keep its single-line display. */
    for (size_t i = 0; i < view->line_table_size; i += 2)
    {
        if (!s->print_work) return -1;
        --s->print_work;
        if (view->line_table[i] == 255) return 0;
    }
    if (!xdc_writer_write(w, "{\n") || !xdc_writer_indent(w, 1)) return -1;
    for (size_t i = 0; i < e->count; ++i)
    {
        if (!s->print_work) return -1;
        --s->print_work;
        if (!py_print_expr(s, w, e->items[i], depth + 1) || !xdc_writer_write(w, ",\n")) return -1;
    }
    return xdc_writer_indent(w, -1) && xdc_writer_write(w, "}") ? 1 : -1;
}

bool py_legacy_proof_keyword_literal(const py_source *s, const py_expr *dict)
{
    /* With no positional star left to print, flattening a literal **mapping
     * into named keywords would change CALL_FUNCTION_EX to CALL_FUNCTION_KW.
     * 3.9's DICT_MERGE provenance already retains that distinction. */
    return s->codes[s->current_code].view.mode < PY(9) && !(dict->flags & 1);
}

bool py_legacy_proof_handler_return(const py_code *c, uint32_t first, uint32_t end)
{
    return c->view.mode < PY(10) && first < end && end <= c->norm.count
        && c->norm.ops[end - 1].id == OP(RETURN_VALUE);
}

int py_legacy_proof_loop(py_source *s, py_code *c, size_t index, uint32_t first, uint32_t end,
    py_loop *outer, unsigned depth, uint32_t *after)
{
    /* Protected POP_BLOCK pairs belong to the legacy block-stack adapter;
     * the unprotected loop-else scan must not pair one with SETUP_LOOP. */
    if (c->exception_count || c->view.mode >= PY(8) || first >= end || end > c->norm.count
        || c->norm.ops[first].raw.id != OP(SETUP_LOOP)) return 0;
    uint32_t target = c->norm.ops[first].target, nesting = 1, pop = first;
    bool exits = false;
    for (uint32_t j = first + 1; j < end && nesting; ++j)
    {
        if (!s->work) goto refuse;
        --s->work;
        if (c->view.mode >= PY(6) && (c->norm.ops[j].flags & PY_GEN_SKIP)) continue; /* K83: hidden async-for protocol blocks */
        if (c->norm.ops[j].raw.id == OP(SETUP_LOOP)) ++nesting;
        if (nesting == 1 && c->norm.ops[j].raw.id == OP(BREAK_LOOP)) exits = true;
        if (c->norm.ops[j].raw.id == OP(POP_BLOCK) && !--nesting) pop = j;
    }
    if (nesting || exits || target <= pop + 1) return 0;
    /* A surrounding if/else can place its branch jump immediately after the
     * loop's POP_BLOCK while SETUP_LOOP still targets the common join. */
    if (pop + 1 < c->norm.count && c->norm.ops[pop + 1].raw.id == OP(JUMP_FORWARD)
        && c->norm.ops[pop + 1].target >= target) return 0;
    if (depth >= 64 || target > end) goto refuse;
    py_code body = *c, otherwise = *c;
    body.first = body.last = otherwise.first = otherwise.last = NULL;
    body.seen_return = otherwise.seen_return = false;
    body.return_value = otherwise.return_value = NULL;
    body.deferred_first = body.deferred_end = otherwise.deferred_first = otherwise.deferred_end = 0;
    py_expr **stack = py_items(s, PY_MAX_STACK);
    size_t top = 0;
    if (!stack || !py_recover_range(s, &body, index, first + 1, pop + 1, stack, &top, outer, depth + 1)
        || top || !body.first || body.first != body.last
        || (body.first->kind != PS_FOR && body.first->kind != PS_WHILE) || body.first->orelse) goto refuse;
    if (!py_recover_range(s, &otherwise, index, pop + 1, target, stack, &top, outer, depth + 1)
        || top || !otherwise.first) goto refuse;
    body.first->orelse = otherwise.first;
    if (c->last) c->last->next = body.first;
    else c->first = body.first;
    c->last = body.first;
    c->seen_return = otherwise.seen_return;
    c->return_value = otherwise.return_value;
    c->owners[first] = PY_NO_INDEX;
    *after = target;
    return 1;
refuse:
    py_reason(c->result, c->norm.ops + first, "legacy loop else boundary/body is not proven");
    return -1;
}

/* Recreate a peephole-packed tuple only when the complete earlier constant
 * pool has a unique first-use order after expanding this one load. */
static bool scalar_equal(py_source *s, xxbyte_python_object a, xxbyte_python_object b)
{
    xxbyte_python_object_desc x, y;
    if (!s->work) return false;
    --s->work;
    if (xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK || x.kind != y.kind) return false;
    switch (x.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE: case XXBYTE_PYTHON_OBJECT_TRUE: case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS: return true;
    case XXBYTE_PYTHON_OBJECT_INT: case XXBYTE_PYTHON_OBJECT_LONG:
        return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && x.int64_value == y.int64_value;
    case XXBYTE_PYTHON_OBJECT_FLOAT: return x.real_bits == y.real_bits;
    case XXBYTE_PYTHON_OBJECT_STR: case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *u, *v;
        if (x.count != y.count || x.count > s->work) return false;
        s->work -= x.count;
        return xxbyte_python_string_bytes(s->file, a, 0, x.count, &u) == XXBYTE_STATUS_OK
            && xxbyte_python_string_bytes(s->file, b, 0, y.count, &v) == XXBYTE_STATUS_OK && (!x.count || !memcmp(u, v, x.count));
    }
    default: return false;
    }
}

/* Multiple peephole-folded positional tuples form one trailing suffix of the
 * legacy constant pool. Expand every suffix load in bytecode order and prove
 * that the earlier constants retain their exact source first-use order. */
static py_expr *legacy_multi_proof_tuple(py_source *s, py_code *c, py_expr *e, uint32_t base)
{
    uint32_t count = c->view.metadata.const_count;
    if (base >= count || count - base > 64) return NULL;
    uint32_t tuples = count - base, total = 0, *offsets, *counts, *elements;
    for (uint32_t i = 0; i < tuples; ++i)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return NULL;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], base + i, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK
            || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > PY_MAX_STACK
            || total > PY_MAX_STACK * 64u - d.count) return NULL;
        total += d.count;
    }
    offsets = xdc_arena_alloc(&s->arena, tuples * sizeof(*offsets));
    counts = xdc_arena_alloc(&s->arena, tuples * sizeof(*counts));
    elements = xdc_arena_alloc(&s->arena, total * sizeof(*elements));
    if (!offsets || !counts || !elements) return NULL;
    total = 0;
    for (uint32_t i = 0; i < tuples; ++i)
    {
        xxbyte_python_object tuple_object;
        xxbyte_python_object_desc d;
        if (!s->work) return NULL;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], base + i, &tuple_object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, tuple_object, &d) != XXBYTE_STATUS_OK) return NULL;
        offsets[i] = total;
        counts[i] = d.count;
        for (uint32_t j = 0; j < d.count; ++j)
        {
            xxbyte_python_object child, candidate;
            xxbyte_python_object_desc value;
            if (!s->work) return NULL;
            --s->work;
            if (xxbyte_python_object_child(s->file, tuple_object, j, &child) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, child, &value) != XXBYTE_STATUS_OK) return NULL;
            if (value.kind != XXBYTE_PYTHON_OBJECT_NONE && value.kind != XXBYTE_PYTHON_OBJECT_TRUE
                && value.kind != XXBYTE_PYTHON_OBJECT_FALSE && value.kind != XXBYTE_PYTHON_OBJECT_ELLIPSIS
                && value.kind != XXBYTE_PYTHON_OBJECT_STR && value.kind != XXBYTE_PYTHON_OBJECT_BYTES
                && value.kind != XXBYTE_PYTHON_OBJECT_FLOAT
                && !((value.kind == XXBYTE_PYTHON_OBJECT_INT || value.kind == XXBYTE_PYTHON_OBJECT_LONG)
                    && (value.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))) return NULL;
            uint32_t found = PY_NO_INDEX;
            for (uint32_t k = 0; k < base; ++k)
            {
                if (!s->work) return NULL;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], k, &candidate) != XXBYTE_STATUS_OK)
                    return NULL;
                if (scalar_equal(s, child, candidate)) { found = k; break; }
            }
            if (found == PY_NO_INDEX) return NULL;
            elements[total++] = found;
        }
    }
    for (size_t j = 0; j < c->view.line_table_size; j += 2)
    {
        if (!s->work) return NULL;
        --s->work;
        if (c->view.line_table[j] == 255) return NULL;
    }
    uint8_t *seen = xdc_arena_alloc(&s->arena, count);
    uint8_t *loaded = xdc_arena_alloc(&s->arena, tuples);
    if (!seen || !loaded) return NULL;
    memset(seen, 0, count);
    memset(loaded, 0, tuples);
    uint32_t next = 0, next_tuple = base;
    if ((c->view.metadata.flags & 1) && c != s->codes + s->root) seen[0] = 1, next = 1;
    for (size_t j = 0; j < c->norm.count; ++j)
    {
        const py_op *op = c->norm.ops + j;
        if (!s->work) return NULL;
        --s->work;
        if (op->flags & (PY_JUMP | PY_SETUP))
        {
            if ((op->flags & PY_SETUP) || !(op->flags & PY_COND) || op->target <= j || op->target > c->norm.count) return NULL;
            for (uint32_t k = (uint32_t)j + 1; k < op->target; ++k)
            {
                if (!s->work) return NULL;
                --s->work;
                if (c->norm.ops[k].id == OP(LOAD_CONST)) return NULL;
            }
            continue;
        }
        if (op->id != OP(LOAD_CONST)) continue;
        uint32_t at = op->arg;
        if (at >= count) return NULL;
        if (at >= base)
        {
            uint32_t index = at - base;
            if (loaded[index] || at != next_tuple) return NULL;
            loaded[index] = 1;
            ++next_tuple;
            for (uint32_t k = 0; k < counts[index]; ++k)
            {
                uint32_t slot = elements[offsets[index] + k];
                if (!s->work) return NULL;
                --s->work;
                if (!seen[slot]) { if (slot != next) return NULL; seen[slot] = 1; ++next; }
            }
        }
        else if (!seen[at]) { if (at != next) return NULL; seen[at] = 1; ++next; }
    }
    if (next != base || next_tuple != count) return NULL;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK) return NULL;
    py_expr *tuple = py_new_expr(s, PE_TUPLE);
    if (!tuple || !(tuple->items = py_items(s, d.count))) return NULL;
    tuple->count = d.count;
    tuple->identity = e->identity;
    tuple->first_op = e->first_op;
    for (uint32_t j = 0; j < d.count; ++j)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, e->object, j, &child) != XXBYTE_STATUS_OK
            || !(tuple->items[j] = py_constant(s, child))) return NULL;
    }
    return tuple;
}

/* 3.6-3.9 share the expanded call after both keyword alternatives.
 * A forward diamond after the folded tuple visits its operands in source
 * order. Retain the scalar slot replay and reject any other transfer. */
static bool keyword_choice(const py_code *c, const py_op *call, uint32_t tuple, size_t pc, size_t *skip)
{
    const py_op *ops = c->norm.ops;
    if (!call || call->raw_arg != 1 || pc <= tuple || ops[pc].raw.id != OP(POP_JUMP_IF_FALSE)) return false;
    uint32_t other = ops[pc].target;
    if (other <= pc + 2 || other >= c->norm.count || ops[other - 1].raw.id != OP(JUMP_FORWARD)) return false;
    uint32_t join = ops[other - 1].target;
    if (join <= other || join >= c->norm.count) return false;
    if (c->view.mode == PY(9))
    {
        if (ops[join].raw.id != OP(DICT_MERGE) || ops[join].arg != 1) return false;
        ++join;
    }
    if (join >= c->norm.count || ops[join].offset != call->offset || ops[join].raw.id != OP(CALL_FUNCTION_EX)) return false;
    *skip = other - 1;
    return true;
}

py_expr *py_legacy_proof_tuple(py_source *s, py_code *c, py_expr *e, const py_op *call)
{
    xxbyte_python_object_desc d;
    uint32_t count = c->view.metadata.const_count;
    if (e->kind != PE_CONST || e->first_op >= c->norm.count || !count
        || c->norm.ops[e->first_op].id != OP(LOAD_CONST)
        || xxbyte_python_object_info(s->file, e->object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !d.count || d.count > PY_MAX_STACK) return NULL;
    uint32_t slot = c->norm.ops[e->first_op].arg;
    uint32_t suffix = count;
    while (suffix)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc trailing;
        if (!s->work) return NULL;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], suffix - 1, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &trailing) != XXBYTE_STATUS_OK
            || trailing.kind != XXBYTE_PYTHON_OBJECT_TUPLE || !trailing.count || trailing.count > PY_MAX_STACK) break;
        --suffix;
    }
    if (slot < suffix && c->view.mode >= PY(7)) return e;
    if (c->view.mode != PY(6) && count - suffix >= 2 && slot >= suffix)
        return legacy_multi_proof_tuple(s, c, e, suffix);
    uint32_t *slots = xdc_arena_alloc(&s->arena, d.count * sizeof(*slots));
    if (!slots) return NULL;
    size_t found = 0;
    for (uint32_t j = 0; j < d.count; ++j)
    {
        xxbyte_python_object child;
        xxbyte_python_object_desc value;
        if (xxbyte_python_object_child(s->file, e->object, j, &child) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, child, &value) != XXBYTE_STATUS_OK) return NULL;
        /* Unsupported scalar/container equality cannot prove that a child
         * lacks an earlier slot. Keep that case a refusal. */
        if (value.kind != XXBYTE_PYTHON_OBJECT_NONE && value.kind != XXBYTE_PYTHON_OBJECT_TRUE
            && value.kind != XXBYTE_PYTHON_OBJECT_FALSE && value.kind != XXBYTE_PYTHON_OBJECT_ELLIPSIS
            && value.kind != XXBYTE_PYTHON_OBJECT_STR && value.kind != XXBYTE_PYTHON_OBJECT_BYTES
            && value.kind != XXBYTE_PYTHON_OBJECT_FLOAT
            && !((value.kind == XXBYTE_PYTHON_OBJECT_INT || value.kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (value.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))) return NULL;
        slots[j] = PY_NO_INDEX;
        for (uint32_t k = 0; k < slot; ++k)
        {
            xxbyte_python_object candidate;
            if (!s->work) return NULL;
            --s->work;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], k, &candidate)
                != XXBYTE_STATUS_OK) return NULL;
            if (scalar_equal(s, child, candidate)) { slots[j] = k; ++found; break; }
        }
    }
    /* AST-folded tuple literals have no separate element slots. Keeping the
     * literal then preserves the original compiler's constant insertion. */
    if (!found && c->view.mode >= PY(7)) return e;
    if (found != d.count || (slot != count - 1 && c->view.mode != PY(6))) return NULL;
    if (slot == count - 1)
    {
        for (size_t j = 0; j < c->view.line_table_size; j += 2)
        { if (!s->work) return NULL; --s->work; if (c->view.line_table[j] == 255) return NULL; }
        uint8_t *seen = xdc_arena_alloc(&s->arena, count);
        if (!seen) return NULL;
        memset(seen, 0, count);
        uint32_t next = 0, loads = 0;
        if ((c->view.metadata.flags & 1) && c != s->codes + s->root) seen[0] = 1, next = 1;
        size_t skip = SIZE_MAX;
        for (size_t j = 0; j < c->norm.count; ++j)
        {
            const py_op *op = c->norm.ops + j;
            if (!s->work) return NULL;
            --s->work;
            if (op->raw.id == OP(SETUP_FINALLY) || op->raw.id == OP(SETUP_EXCEPT)) return NULL;
            if ((op->flags & PY_JUMP) && j != skip
                && (skip != SIZE_MAX || !keyword_choice(c, call, e->first_op, j, &skip))) return NULL;
            if (op->id != OP(LOAD_CONST)) continue;
            bool expand = op->arg == slot;
            if (expand) ++loads;
            for (uint32_t k = 0; k < (expand ? d.count : 1); ++k)
            {
                if (!s->work) return NULL;
                --s->work;
                uint32_t at = expand ? slots[k] : op->arg;
                if (at >= count) return NULL;
                if (!seen[at]) { if (at != next) return NULL; seen[at] = 1; ++next; }
            }
        }
        if (loads != 1 || next != slot) return NULL;
    }
    py_expr *tuple = py_new_expr(s, PE_TUPLE);
    if (!tuple || !(tuple->items = py_items(s, d.count))) return NULL;
    tuple->count = d.count;
    tuple->identity = e->identity;
    tuple->first_op = e->first_op;
    for (uint32_t j = 0; j < d.count; ++j)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(s->file, e->object, j, &child) != XXBYTE_STATUS_OK
            || !(tuple->items[j] = py_constant(s, child))) return NULL;
    }
    return tuple;
}

bool py_legacy_folded_true_return(py_source *s, const py_code *c, uint32_t pc)
{
    if (!s || !c || pc != 1 || c->view.mode < PY(6) || c->view.mode > PY(9)
        || c->norm.count != 4 || c->view.metadata.const_count != 4) return false;
    const py_op *o = c->norm.ops;
    if (o[0].raw.id != OP(LOAD_CONST) || o[0].arg != 2 || o[1].raw.id != OP(RETURN_VALUE)
        || o[2].raw.id != OP(LOAD_CONST) || o[2].arg != 3 || o[3].raw.id != OP(RETURN_VALUE)) return false;
    xxbyte_python_object objects[4];
    xxbyte_python_object_desc d[4];
    for (uint32_t i = 0; i < 4; ++i)
    {
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &objects[i]) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, objects[i], &d[i]) != XXBYTE_STATUS_OK) return false;
    }
    if (d[0].kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    if (!(d[1].kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((d[1].kind == XXBYTE_PYTHON_OBJECT_INT || d[1].kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d[1].flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d[1].int64_value))) return false;
    for (uint32_t i = 2; i < 4; ++i)
    {
        if (!((d[i].kind == XXBYTE_PYTHON_OBJECT_TRUE || d[i].kind == XXBYTE_PYTHON_OBJECT_FALSE)
            || ((d[i].kind == XXBYTE_PYTHON_OBJECT_INT || d[i].kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (d[i].flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)))) return false;
    }
    return objects[1] != objects[2] && objects[1] != objects[3] && objects[2] != objects[3];
}

bool py_legacy_folded_true_stmt(py_source *s, const py_code *c, uint32_t pc, uint32_t *condition_slot)
{
    if (!s || !c || pc + 3 >= c->norm.count || c->view.mode < PY(6) || c->view.mode > PY(9)) return false;
    const py_op *o = c->norm.ops;
    if (o[pc].raw.id != OP(LOAD_CONST) || o[pc + 1].raw.id != OP(JUMP_FORWARD)
        || o[pc + 2].raw.id != OP(LOAD_CONST) || o[pc + 3].raw.id != OP(POP_TOP)
        || o[pc + 1].target != pc + 3) return false;
    uint32_t true_slot = o[pc].arg, dead_slot = o[pc + 2].arg;
    if (true_slot < 1 || dead_slot != true_slot + 1 || dead_slot >= c->view.metadata.const_count) return false;
    uint32_t slots[3] = { true_slot - 1, true_slot, dead_slot };
    xxbyte_python_object objects[3];
    xxbyte_python_object_desc d[3];
    for (uint32_t i = 0; i < 3; ++i)
    {
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slots[i], &objects[i]) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, objects[i], &d[i]) != XXBYTE_STATUS_OK) return false;
    }
    if (!(d[0].kind == XXBYTE_PYTHON_OBJECT_TRUE
        || ((d[0].kind == XXBYTE_PYTHON_OBJECT_INT || d[0].kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d[0].flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d[0].int64_value))) return false;
    for (uint32_t i = 1; i < 3; ++i)
    {
        if (!((d[i].kind == XXBYTE_PYTHON_OBJECT_TRUE || d[i].kind == XXBYTE_PYTHON_OBJECT_FALSE)
            || ((d[i].kind == XXBYTE_PYTHON_OBJECT_INT || d[i].kind == XXBYTE_PYTHON_OBJECT_LONG)
                && (d[i].flags & XXBYTE_PYTHON_OBJECT_HAS_INT64)))) return false;
    }
    if (!(objects[0] != objects[1] && objects[0] != objects[2] && objects[1] != objects[2])) return false;
    if (condition_slot) *condition_slot = slots[0];
    return true;
}

/* R6: a 3.6 comprehension child is recovered by py_comprehension_child, which
 * does not pass py_legacy_finish: check its element and filters the same way. */
bool py_legacy_proof_comp_not(py_source *s, py_code *c, const py_expr *e)
{
    if (c->view.mode != PY(6) || !e) return true;
    int found = jump_not(s, c, e->a, false, 0);
    if (!found) found = jump_not(s, c, e->b, false, 0);
    for (const py_comp_clause *cl = e->clauses; !found && cl; cl = cl->next)
        if (cl->filter) found = jump_not(s, c, cl->value, false, 0);
    if (!found) return true;
    py_reason(c->result, NULL, found > 0 ? "3.6 Boolean test needs a jump-level not that its compiler evaluates as a value"
        : "source node/allocation/work limit");
    return false;
}
