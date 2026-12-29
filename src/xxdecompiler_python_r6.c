/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_r6.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_fold36.h"
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n
#define PY(n) XXBYTE_PYTHON_MODE(3, n)
#define R6_NAMES 4096u

static bool legacy(const py_code *c)
{
    return c->view.mode >= PY(6) && c->view.mode <= PY(9);
}
/* 0: not a name operation, 1: the scope spelling (*_NAME), 2: the global
 * spelling (*_GLOBAL). */
static int name_kind(uint32_t raw)
{
    switch (raw)
    {
    case OP(LOAD_NAME): case OP(STORE_NAME): case OP(DELETE_NAME):
        return 1;
    case OP(LOAD_GLOBAL): case OP(STORE_GLOBAL): case OP(DELETE_GLOBAL):
        return 2;
    default:
        return 0;
    }
}
bool py_r6_name_spelling(py_source *s, py_code *c)
{
    if ((!legacy(c) && c->view.mode != PY(10)) || !c->norm.count) return true;
    /* A function body (CO_NEWLOCALS) never spells a name *_NAME in Python 3:
     * it has no exec-modified or star-imported locals. Every printed name in
     * it compiles to a fast, cell or global access. */
    if (c->view.metadata.flags & 2u)
    {
        for (uint32_t pc = 0; pc < c->norm.count; ++pc)
        {
            if (!s->work)
            {
                py_reason(c->result, NULL, "legacy name spelling proof exceeds its work limit");
                return false;
            }
            --s->work;
            if (name_kind(c->norm.ops[pc].raw.id) == 1)
            {
                py_reason(c->result, c->norm.ops + pc, "legacy function body spells a name with a module/class scope operation");
                return false;
            }
        }
        return true;
    }
    uint32_t names = c->view.metadata.name_count;
    if (names > R6_NAMES)
    {
        py_reason(c->result, NULL, "legacy module/class name spelling proof exceeds its table limit");
        return false;
    }
    uint8_t *kinds = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)names + 1);
    if (!kinds)
    {
        py_reason(c->result, NULL, "legacy module/class name spelling proof exceeds its work limit");
        return false;
    }
    memset(kinds, 0, (size_t)names + 1);
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!s->work)
        {
            py_reason(c->result, NULL, "legacy module/class name spelling proof exceeds its work limit");
            return false;
        }
        --s->work;
        int kind = name_kind(p->raw.id);
        if (!kind || p->raw_arg >= names) continue;
        kinds[p->raw_arg] |= (uint8_t)(p->raw.id == OP(STORE_GLOBAL) || p->raw.id == OP(DELETE_GLOBAL) ? 4u : (unsigned)kind);
    }
    /* Outside a function the printer declares a name global from a global
     * store or deletion, and a declared name is spelled *_GLOBAL at every use:
     * a body that also spells it *_NAME, or reads an undeclared name with the
     * global spelling, has no source form. The one compiler-made global read
     * is the AssertionError of an assert statement. */
    for (uint32_t i = 0; i < names; ++i)
    {
        if (!s->work)
        {
            py_reason(c->result, NULL, "legacy module/class name spelling proof exceeds its work limit");
            return false;
        }
        --s->work;
        /* A global declaration in a class body also drops the class prefix of
         * the qualified names below it; that spelling is not proven. */
        if ((kinds[i] & 4u) && c->class_body)
        {
            py_reason(c->result, NULL, "legacy class body global declaration is not proven");
            return false;
        }
        if ((kinds[i] & 4u) && (kinds[i] & 1u))
        {
            py_reason(c->result, NULL, "legacy module/class body mixes scope and global spellings of one name");
            return false;
        }
        if ((kinds[i] & 2u) && !(kinds[i] & 4u))
        {
            xxbyte_python_object object;
            const char *text = xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], i, &object) == XXBYTE_STATUS_OK
                ? py_text(s, object, false) : NULL;
            if (!text || strcmp(text, "AssertionError"))
            {
                py_reason(c->result, NULL, "legacy module/class body reads an undeclared name with the global spelling");
                return false;
            }
        }
    }
    return true;
}
bool py_r6_bare_reraiser(py_source *s, py_code *c, const py_try_region *r, const exception_handler *h)
{
    if (c->view.mode < PY(6) || c->view.mode > PY(9) || !h->bare || !r->dispatch || h->first >= h->end
        || h->end > c->norm.count) return true;
    const py_op *ops = c->norm.ops, *exit = ops + r->dispatch - 1;
    /* Only the layout where the normal try exit names the continuation: the
     * bare handler then ends exactly at that label. */
    if ((exit->raw.id != OP(JUMP_FORWARD) && exit->raw.id != OP(JUMP_ABSOLUTE)) || exit->target != h->end) return true;
    const py_op *last = ops + h->end - 1;
    /* 3.6/3.7 erase the reraiser after a terminal return. Only the restored
     * fallthrough exit has the additional retained-marker contract here. */
    if (c->view.mode <= PY(7) && (h->end < 2
        || (last->raw.id != OP(JUMP_FORWARD) && last->raw.id != OP(JUMP_ABSOLUTE))
        || ops[h->end - 2].raw.id != OP(POP_EXCEPT))) return true;
    /* 3.6-3.9 close the handler part with the unmatched END_FINALLY or
     * RERAISE in front of that label, behind the bare handler's own exit, and
     * the peephole pass keeps it even behind a return. */
    /* RERAISE takes no argument in 3.9: its argument byte is ignored. */
    if (c->view.mode <= PY(8) ? last->raw.id == OP(END_FINALLY) : last->raw.id == OP(RERAISE)) return true;
    (void)s;
    py_reason(c->result, last, "legacy bare handler lacks the unmatched reraise in front of its continuation");
    return false;
}
/* 3.6-3.9 compile an if statement whose whole test is a constant without the
 * test: compiler_if keeps only the suite the constant selects. A printed
 * constant test therefore never reproduces a test instruction. */
static int constant_tests(py_source *s, const py_stmt *st, unsigned depth)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (st->kind == PS_IF && (st->flags & PY_STMT_DEAD_NAMES_GUARD)) continue;
        if (st->kind == PS_IF && !(st->flags & PY_STMT_FOLDED_LEADING_IF) && st->a && st->a->kind == PE_CONST) return 1;
        int found = constant_tests(s, st->body, depth + 1);
        if (!found) found = constant_tests(s, st->orelse, depth + 1);
        if (!found) found = constant_tests(s, st->finalbody, depth + 1);
        for (const py_handler *h = st->handlers; !found && h; h = h->next) found = constant_tests(s, h->body, depth + 1);
        if (found) return found;
    }
    return 0;
}
bool py_r6_constant_test(py_source *s, py_code *c)
{
    if (!legacy(c) && c->view.mode != PY(10)) return true;
    int found = constant_tests(s, c->first, 0);
    if (!found) return true;
    py_reason(c->result, NULL, found < 0 ? "legacy constant-test proof exceeds its work/depth limit"
        : "legacy if statement with a constant test has no compiler test spelling");
    return false;
}
static bool table_refusal(py_code *c, const py_op *p, const char *why)
{
    py_reason(c->result, p, why);
    return false;
}
static bool deref_op(uint32_t raw)
{
    return raw == OP(LOAD_DEREF) || raw == OP(STORE_DEREF) || raw == OP(DELETE_DEREF) || raw == OP(LOAD_CLOSURE)
        || raw == OP(LOAD_CLASSDEREF);
}
static bool fast_op(uint32_t raw)
{
    return raw == OP(LOAD_FAST) || raw == OP(STORE_FAST) || raw == OP(DELETE_FAST);
}
/* Names of one table in ascending code point order, as symtable.c sorts them. */
static int sorted_table(py_source *s, const py_code *c, xxbyte_python_code_field field, uint32_t count)
{
    const char *previous = NULL;
    for (uint32_t i = 0; i < count; ++i)
    {
        xxbyte_python_object name;
        if (!s->work) return -1;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[field], i, &name) != XXBYTE_STATUS_OK) return 0;
        const char *text = py_text(s, name, false);
        if (!text || (previous && strcmp(previous, text) >= 0)) return 0;
        previous = text;
    }
    return 1;
}
bool py_r6_comp_tables(py_source *s, py_code *c)
{
    if (!legacy(c) && c->view.mode != PY(10)) return true;
    if (c->view.mode == PY(10))
    {
        uint32_t first = 0;
        while (first < c->norm.count && ((c->norm.ops[first].flags & PY_GEN_SKIP)
            || c->norm.ops[first].id == OP(RESUME) || c->norm.ops[first].id == OP(COPY_FREE_VARS)))
        {
            if (!s->work) return table_refusal(c, NULL, "3.10 comprehension input proof exceeds its work limit");
            --s->work;
            ++first;
        }
        const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
        const char *parameter = c->locals && c->view.metadata.fast_count ? py_text(s, c->locals[0], false) : NULL;
        uint32_t kind = first < c->norm.count ? c->norm.ops[first].id : 0;
        const char *expected = kind == OP(BUILD_LIST) ? "<listcomp>" : kind == OP(BUILD_SET) ? "<setcomp>"
            : kind == OP(BUILD_MAP) ? "<dictcomp>" : NULL;
        if (!expected || !name || strcmp(name, expected) || !parameter || strcmp(parameter, ".0")
            || c->view.metadata.argcount != 1 || c->view.metadata.posonlyargcount || c->view.metadata.kwonlyargcount
            || (c->view.metadata.flags & 3u) != 3u || (c->view.metadata.flags & (4u | 8u | 0x20u | 0x200u)))
            return table_refusal(c, NULL, "3.10 comprehension name, kind or implicit parameter layout differs from its compiler spelling");
    }
    uint32_t locals = c->view.metadata.local_count, names = c->view.metadata.name_count;
    uint32_t cells = c->view.metadata.cell_count, frees = c->view.metadata.free_count;
    if (locals > R6_NAMES || names > R6_NAMES || cells > R6_NAMES || frees > R6_NAMES || !locals)
        return table_refusal(c, NULL, "legacy comprehension table proof exceeds its table limit");
    uint8_t *seen = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)locals + names + cells + frees + 1);
    if (!seen) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
    memset(seen, 0, (size_t)locals + names + cells + frees + 1);
    uint8_t *seen_name = seen + locals, *seen_deref = seen_name + names;
    /* The code generator allocates a co_varnames or co_names slot at the
     * first use of the name; a comprehension body is emitted in source order
     * and nothing in it is reordered later, so first uses come in slot order.
     * Slot 0 is the .0 parameter. */
    uint32_t next_local = 1, next_name = 0, next_const = 0, consts = c->view.metadata.const_count;
    seen[0] = 1;
    /* 3.7-3.9 fold constants before code generation, so co_consts slots
     * also follow first use. 3.6 appends peephole fold results: a rebuilt
     * fold history has its own order proof, and the operand slots of the
     * other folds stay unloaded (K65's pool proof accepted each of them), so
     * the loaded slots alone follow first use. */
    bool const_order = (c->view.mode >= PY(7) || !py_fold36_active(s, c)) && consts <= R6_NAMES;
    uint8_t *seen_const = const_order ? (uint8_t *)xdc_arena_alloc(&s->arena, 2 * (size_t)consts + 1) : NULL;
    uint8_t *loaded_const = seen_const ? seen_const + consts : NULL;
    if (const_order && !seen_const) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
    if (seen_const) memset(seen_const, 0, 2 * (size_t)consts + 1);
    for (uint32_t pc = 0; loaded_const && pc < c->norm.count; ++pc)
    {
        if (!s->work) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
        --s->work;
        if (c->norm.ops[pc].raw.id == OP(LOAD_CONST) && c->norm.ops[pc].raw_arg < consts) loaded_const[c->norm.ops[pc].raw_arg] = 1;
    }
    uint8_t *stored = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)locals + 1);
    if (!stored) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
    memset(stored, 0, (size_t)locals + 1);
    stored[0] = 1;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!s->work) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
        --s->work;
        uint32_t raw = p->raw.id, arg = p->raw_arg;
        if (c->view.mode == PY(10) && raw == OP(LOAD_CONST) && pc + 1 < c->norm.count
            && (c->norm.ops[pc + 1].flags & PY_COND))
            return table_refusal(c, p, "3.10 comprehension has a constant compiler-folded filter test");
        if ((raw == OP(STORE_FAST) || raw == OP(DELETE_FAST)) && arg < locals) stored[arg] = 1;
        if (fast_op(raw) && arg < locals && !seen[arg])
        {
            if (arg != next_local) return table_refusal(c, p, "legacy comprehension local is not allocated in first-use order");
            seen[arg] = 1;
            ++next_local;
        }
        else if (p->raw.operand_count && p->raw.operands[0].type == XXBYTE_OPERAND_INDEX
            && p->raw.operands[0].kind == XXBYTE_INDEX_NAME && arg < names && !seen_name[arg])
        {
            if (arg != next_name) return table_refusal(c, p, "legacy comprehension name is not allocated in first-use order");
            seen_name[arg] = 1;
            ++next_name;
        }
        else if (deref_op(raw) && arg < cells + frees) seen_deref[arg] = 1;
        else if (seen_const && raw == OP(LOAD_CONST) && arg < consts && !seen_const[arg])
        {
            while (next_const < consts && !loaded_const[next_const]) ++next_const;
            if (arg != next_const) return table_refusal(c, p, "legacy comprehension constant is not allocated in first-use order");
            seen_const[arg] = 1;
            ++next_const;
        }
    }
    if (next_local != locals) return table_refusal(c, NULL, "legacy comprehension local slot is not used by its body");
    if (next_name != names) return table_refusal(c, NULL, "legacy comprehension name slot is not used by its body");
    /* A local without a binding in the body would be a global name. */
    for (uint32_t i = 1; i < locals; ++i)
        if (!stored[i]) return table_refusal(c, NULL, "legacy comprehension local is never bound by its body");
    /* A free variable exists only because the body (or a nested scope it
     * creates) uses it; both cell and free names are sorted. */
    for (uint32_t i = 0; i < frees; ++i)
        if (!seen_deref[cells + i]) return table_refusal(c, NULL, "legacy comprehension free variable is not used by its body");
    int order = sorted_table(s, c, XXBYTE_PYTHON_CODE_FREEVARS, frees);
    if (order > 0) order = sorted_table(s, c, XXBYTE_PYTHON_CODE_CELLVARS, cells);
    if (order < 0) return table_refusal(c, NULL, "legacy comprehension table proof exceeds its work limit");
    if (!order) return table_refusal(c, NULL, "legacy comprehension cell or free variables are not in compiler order");
    /* The child does not pass py_recover: apply the body name-spelling facts here. */
    return py_r6_name_spelling(s, c) && py_r6_scope_facts(s, c);
}
static const char *local_text(py_source *s, const py_code *c, uint32_t slot)
{
    return c->locals && slot < c->view.metadata.fast_count ? py_text(s, c->locals[slot], false) : NULL;
}
/* True when the body at index or one of its enclosing bodies is a function scope. */
static bool nested_above(py_source *s, size_t at)
{
    for (unsigned depth = 0; depth < 64 && at < s->count; ++depth)
    {
        if (s->codes[at].view.metadata.flags & 2u) return true;
        if (at == s->root || s->codes[at].parent == at) return false;
        at = s->codes[at].parent;
    }
    return false;
}
static int printed_dead_binding(py_source *s, const py_stmt *st, const py_expr *target, unsigned depth)
{
    if (depth > 64) return -1;
    for (; st; st = st->next)
    {
        if (!s->work) return -1;
        --s->work;
        if (st->kind == PS_ASSIGN && st->a && (st->a == target
            || (st->a->kind == PE_NAME && target->text && st->a->text && !strcmp(st->a->text, target->text)))) return 1;
        if (st->kind == PS_DEF) continue;
        int found = printed_dead_binding(s, st->body, target, depth + 1);
        if (!found) found = printed_dead_binding(s, st->orelse, target, depth + 1);
        if (!found) found = printed_dead_binding(s, st->finalbody, target, depth + 1);
        for (const py_handler *h = st->handlers; !found && h; h = h->next)
            found = printed_dead_binding(s, h->body, target, depth + 1);
        if (found) return found;
    }
    return 0;
}
/* Facts of one function body's name table use (3.6-3.9):
 *  - a parameter that is also a cell variable lives in its cell: the code
 *    generator never reads or writes its fast slot;
 *  - a name spelled *_GLOBAL is never a local, cell or free variable of the
 *    body (a global declaration of a parameter or local is a syntax error).
 * Every body: CO_NESTED is set exactly on a function body enclosed by another
 * function body (compute_code_flags). */
bool py_r6_scope_facts(py_source *s, py_code *c)
{
    if ((!legacy(c) && c->view.mode != PY(10)) || !c->norm.count) return true;
    uint32_t flags = c->view.metadata.flags;
    /* compute_code_flags sets CO_NESTED on a function block (CO_NEWLOCALS)
     * that has a function block among its enclosing scopes; never on a class
     * or module body. */
    bool expected = false, known = c == s->codes + s->root;
    size_t at = c->parent;
    for (unsigned depth = 0; !known && depth < 64 && at < s->count; ++depth)
    {
        if (s->codes[at].view.metadata.flags & 2u) { expected = true; known = true; break; }
        if (s->codes + at == s->codes + s->root) { known = true; break; }
        at = s->codes[at].parent;
    }
    expected = expected && (flags & 2u);
    if (known && ((flags & 0x10u) != 0) != expected)
    {
        py_reason(c->result, NULL, "legacy CO_NESTED flag does not match the enclosing scope");
        return false;
    }
    /* A body prints its children's creation sites: a child whose CO_NESTED
     * flag no source can give makes this body unrepresentable too. */
    if (c >= s->codes && c < s->codes + s->count)
    {
        size_t self = (size_t)(c - s->codes);
        for (size_t j = 0; j < s->count; ++j)
        {
            if (!s->work) goto limit;
            --s->work;
            if (j == self || s->codes[j].parent != self) continue;
            uint32_t child = s->codes[j].view.metadata.flags;
            bool nested = (child & 2u) && nested_above(s, self);
            if (((child & 0x10u) != 0) != nested)
            {
                py_reason(c->result, NULL, "legacy child CO_NESTED flag does not match its enclosing scope");
                return false;
            }
        }
    }
    if (!(flags & 2u) || !c->locals) return true;
    uint32_t locals = c->view.metadata.local_count, cells = c->view.metadata.cell_count, all = c->view.metadata.fast_count;
    if (locals > R6_NAMES || cells > R6_NAMES || all > 3u * R6_NAMES)
    {
        py_reason(c->result, NULL, "legacy scope-fact proof exceeds its table limit");
        return false;
    }
    uint8_t *bound = NULL;
    if (c->view.mode == PY(10))
    {
        uint64_t parameter_count = (uint64_t)c->view.metadata.argcount + c->view.metadata.kwonlyargcount
            + ((flags & 4u) ? 1u : 0u) + ((flags & 8u) ? 1u : 0u);
        if (parameter_count > locals)
            return table_refusal(c, NULL, "3.10 parameter layout exceeds its local table");
        uint32_t parameters = (uint32_t)parameter_count;
        bound = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)locals + 1);
        if (!bound) goto limit;
        memset(bound, 0, (size_t)locals + 1);
        memset(bound, 1, parameters);
        if (c->dead_locals)
            for (size_t j = 0; j < c->dead_locals->count; ++j)
                for (uint32_t i = parameters; i < locals; ++i)
                {
                    if (!s->work) goto limit;
                    --s->work;
                    const py_expr *e = c->dead_locals->items[j];
                    const char *name = local_text(s, c, i);
                    if (e && e->text && name && !strcmp(e->text, name))
                    {
                        int found = printed_dead_binding(s, c->first, e, 0);
                        if (found < 0) goto limit;
                        if (found) bound[i] = 1;
                    }
                }
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = c->norm.ops + pc;
        if (!s->work) goto limit;
        --s->work;
        if (bound && (p->raw.id == OP(STORE_FAST) || p->raw.id == OP(DELETE_FAST)) && p->raw_arg < locals)
            bound[p->raw_arg] = 1;
        const char *name = NULL;
        if (fast_op(p->raw.id) && p->raw_arg < locals && cells)
        {
            name = local_text(s, c, p->raw_arg);
            for (uint32_t i = 0; name && i < cells; ++i)
            {
                if (!s->work) goto limit;
                --s->work;
                const char *cell = local_text(s, c, locals + i);
                if (cell && !strcmp(cell, name))
                {
                    py_reason(c->result, p, "legacy fast access of a parameter that lives in a cell");
                    return false;
                }
            }
        }
        else if (name_kind(p->raw.id) == 2)
        {
            xxbyte_python_object object;
            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], p->raw_arg, &object) != XXBYTE_STATUS_OK)
                continue;
            name = py_text(s, object, false);
            for (uint32_t i = 0; name && i < all; ++i)
            {
                if (!s->work) goto limit;
                --s->work;
                const char *local = local_text(s, c, i);
                if (local && !strcmp(local, name))
                {
                    py_reason(c->result, p, "legacy global access of a name the body binds locally");
                    return false;
                }
            }
        }
    }
    for (uint32_t pc = 0; bound && pc < c->norm.count; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        const py_op *p = c->norm.ops + pc;
        if (p->raw.id == OP(LOAD_FAST) && p->raw_arg < locals && !bound[p->raw_arg])
        {
            py_reason(c->result, p, "3.10 fast local has no parameter, source binding or recovered dead binding");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "legacy scope-fact proof exceeds its work limit");
    return false;
}
/* Bytes a jump argument may use: one per instruction unit with its prefixes. */
static bool fits(const py_op *p, uint64_t value)
{
    uint64_t room = p->raw.size >= 8 ? UINT64_C(0xffffffff) : p->raw.size >= 6 ? UINT64_C(0xffffff)
        : p->raw.size >= 4 ? UINT64_C(0xffff) : UINT64_C(0xff);
    return value <= room;
}
bool py_r6_multi_dead_jumps(py_source *s, py_code *c)
{
    if (!legacy(c) || !c->norm.count) return true;
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        const py_op *p = ops + pc;
        if (!s->work) goto limit;
        --s->work;
        if (!(p->flags & PY_LEGACY_DEAD) || (p->raw.id != OP(JUMP_FORWARD) && p->raw.id != OP(JUMP_ABSOLUTE))
            || p->target >= c->norm.count || p->target <= pc) continue;
        const py_op *t = ops + p->target;
        bool threaded = (t->raw.id == OP(JUMP_FORWARD) || t->raw.id == OP(JUMP_ABSOLUTE)) && t->target < c->norm.count
            && p->target != pc;
        if (p->raw.id == OP(JUMP_FORWARD))
        {
            /* The peephole pass retargets a jump to an unconditional jump and
             * spells it JUMP_ABSOLUTE whenever the final address fits. */
            if (threaded && fits(p, ops[t->target].offset))
            {
                py_reason(c->result, p, "legacy inaccessible jump is not threaded like the compiler threads it");
                return false;
            }
            continue;
        }
        /* A forward JUMP_ABSOLUTE is a threaded suite exit: its label holds an
         * unconditional jump to the same final target behind it. */
        bool witness = false;
        for (uint32_t j = pc + 1; !witness && j < c->norm.count; ++j)
        {
            if (!s->work) goto limit;
            --s->work;
            witness = (ops[j].raw.id == OP(JUMP_FORWARD) || ops[j].raw.id == OP(JUMP_ABSOLUTE)) && ops[j].target == p->target;
        }
        if (!witness)
        {
            py_reason(c->result, p, "legacy inaccessible forward JUMP_ABSOLUTE has no threading witness");
            return false;
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "legacy inaccessible jump proof exceeds its work limit");
    return false;
}
static uint32_t input_target(const py_code *c, const py_op *p)
{
    if (!p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) return PY_NO_INDEX;
    uint64_t offset = p->raw.operands[0].value;
    if (offset >= c->view.metadata.code_size || (offset & 1u)) return PY_NO_INDEX;
    return c->norm.offsets[offset / 2];
}
static const py_stmt *statement_if(py_source *s, const py_stmt *st, uint32_t owner, unsigned depth)
{
    if (depth > 64) { s->work = 0; return NULL; }
    for (; st; st = st->next)
    {
        if (!s->work) return NULL;
        --s->work;
        if (st->kind == PS_IF && st->identity == owner) return st;
        if (st->kind == PS_DEF) continue;
        const py_stmt *found = statement_if(s, st->body, owner, depth + 1);
        if (!found && s->work) found = statement_if(s, st->orelse, owner, depth + 1);
        if (!found && s->work) found = statement_if(s, st->finalbody, owner, depth + 1);
        for (const py_handler *h = st->handlers; !found && s->work && h; h = h->next)
            found = statement_if(s, h->body, owner, depth + 1);
        if (found || !s->work) return found;
    }
    return NULL;
}
/* A small acyclic 3.10 if/else whose then suite ends in raise still needs a
 * physical exit block when an inner test skips that raise and the else suite.
 * Its compiler keeps the forward jump or clones the terminal continuation. */
static bool simple_exits310(py_source *s, py_code *c)
{
    if (c->view.mode != PY(10) || c->exception_count || c->norm.generator
        || c->view.metadata.code_size >= 256u) return true;
    const py_op *ops = c->norm.ops;
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        uint32_t target = input_target(c, ops + pc);
        if (target <= pc || (ops[pc].flags & PY_SETUP)) return true;
    }
    for (uint32_t pc = 0; pc < c->norm.count; ++pc)
    {
        if (!s->work) goto limit;
        --s->work;
        if (ops[pc].raw.id != OP(POP_JUMP_IF_FALSE) && ops[pc].raw.id != OP(POP_JUMP_IF_TRUE)) continue;
        uint32_t end = input_target(c, ops + pc);
        if (end <= pc + 1 || end >= c->norm.count || ops[end - 1].raw.id != OP(RAISE_VARARGS)) continue;
        const py_stmt *outer = c->owners ? statement_if(s, c->first, c->owners[pc], 0) : NULL;
        if (!s->work) goto limit;
        if (!outer || !outer->orelse) continue;
        for (uint32_t j = pc + 1; j + 1 < end; ++j)
        {
            if (!s->work) goto limit;
            --s->work;
            if (ops[j].raw.id != OP(POP_JUMP_IF_FALSE) && ops[j].raw.id != OP(POP_JUMP_IF_TRUE)) continue;
            uint32_t target = input_target(c, ops + j);
            if (target > end && target < c->norm.count)
            {
                const py_stmt *inner = statement_if(s, outer->body, c->owners[j], 0);
                if (!s->work) goto limit;
                if (!inner || inner->orelse) continue;
                py_reason(c->result, ops + j, "3.10 conditional exit bypasses a missing compiler jump after raise");
                return false;
            }
        }
    }
    return true;
limit:
    py_reason(c->result, NULL, "3.10 conditional exit proof exceeds its work limit");
    return false;
}
bool py_r6_input(py_source *s, py_code *c)
{
    /* A metadata-only local may be reconstructed in an unreachable suite.
     * Without that binding a printed fast load would become a global read. */
    if (c->view.mode >= PY(11) && c->dead_locals)
        for (size_t i = 0; i < c->dead_locals->count; ++i)
        {
            int found = printed_dead_binding(s, c->first, c->dead_locals->items[i], 0);
            if (found <= 0)
            {
                py_reason(c->result, NULL, found < 0 ? "local binding proof exceeds its work limit"
                                                    : "local has no binding in the recovered body");
                return false;
            }
        }
    /* In this bounded one-byte body the peephole pass cannot be disabled by
     * a 255-byte source-line span. Extended-argument threading has a separate
     * compiler history and is deliberately outside this proof. */
    if (legacy(c) && !c->exception_count && c->view.metadata.code_size < 256u)
        for (uint32_t pc = 0; pc < c->norm.count; ++pc)
        {
            if (!s->work)
            {
                py_reason(c->result, NULL, "legacy conditional exit proof exceeds its work limit");
                return false;
            }
            --s->work;
            const py_op *p = c->norm.ops + pc;
            if ((p->raw.id != OP(POP_JUMP_IF_FALSE) && p->raw.id != OP(POP_JUMP_IF_TRUE))
                || !p->raw.operand_count || p->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
            uint64_t offset = p->raw.operands[0].value;
            if (offset >= c->view.metadata.code_size || (offset & 1u)) continue;
            uint32_t target = c->norm.offsets[offset / 2];
            if (target <= pc || target >= c->norm.count || c->norm.ops[target - 1].raw.id != OP(RAISE_VARARGS)) continue;
            const py_op *jump = c->norm.ops + target;
            if ((jump->raw.id != OP(JUMP_FORWARD) && jump->raw.id != OP(JUMP_ABSOLUTE))
                || !jump->raw.operand_count || jump->raw.operands[0].type != XXBYTE_OPERAND_BRANCH) continue;
            uint64_t final = jump->raw.operands[0].value;
            /* A conditional entry makes this otherwise inaccessible suite exit
             * reachable. The peephole pass threads it past the raising suite
             * when the final absolute address fits the original instruction.
             * This is narrower than forbidding all conditional-to-jump edges:
             * loop/block labels and backward targets have other histories. */
            if (final > offset && final < c->view.metadata.code_size && !(final & 1u) && fits(p, final))
            {
                py_reason(c->result, p, "legacy conditional jump reaches an unthreaded exit after raise");
                return false;
            }
        }
    return py_r6_name_spelling(s, c) && py_r6_constant_test(s, c) && py_r6_scope_facts(s, c) && simple_exits310(s, c);
}
