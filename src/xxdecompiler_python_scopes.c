/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#include "xxdecompiler_python_source.h"
#include "xxdecompiler_python_history62.h"
#include "xxdecompiler_python_k42.h"
#include "xxdecompiler_python_k53.h"
#include "xxdecompiler_python_k59.h"
#include "xxdecompiler_python_k68.h"
#include "xxdecompiler_python_k70.h"
#include "xxdecompiler_python_k78.h"
#include "xxdecompiler_python_legacy_tests.h"
#include "xxdecompiler_python_legacy_proof.h"
#include "xxdecompiler_python_tables.h"
#include "xxdecompiler_python_allocation.h"
#include "xxdecompiler_python_binding_provenance.h"
#include "xxdecompiler_python_legacy_history.h"
#include "xxdecompiler_python_fold36.h"
#include "xxdecompiler_python_releases.h"
#include "xxdecompiler_python_module314.h"
#include "xxdecompiler_python_k91.h"
#include <stdlib.h>
#include <string.h>
typedef struct name_order
{
    py_source *s;
    py_code *c;
    uint8_t *seen, *locals, *constants;
    uint32_t next, next_local, next_constant, last_set, static_slot;
    uint32_t legacy_limit;
    bool check_constants, dead, atomic_constant, legacy, map_keys, generated;
    bool legacy_prefix;
    py_stmt *pending_finally;
    xxbyte_python_object deferred_none;
    unsigned with_depth, with_loop; /* 3.14 open with statements: in total, since the innermost loop */
    unsigned handler_depth, handler_loop; /* K53: open named except handlers, likewise */
    bool k53_handlers; /* K53: named-handler cleanup None is modelled */
    py_k68_pool *pool;
    bool folded_result;
    bool pattern; /* K86: walking a match pattern (no expression can replace a literal there) */
    const uint8_t *late_tuples;
    uint32_t late_next;
} name_order;
enum { CONSTANT_GENERATED = 1, CONSTANT_FOLDED = 2 };
static bool pool_entry(py_source *s, xxbyte_python_object object)
{
    xxbyte_python_object_desc d;
    return xxbyte_python_object_info(s->file, object, &d) == XXBYTE_STATUS_OK;
}
/* Claim one constant slot in source-allocation order. The slots before it that
 * the traversal has not produced yet prove another compiler order. */
static bool constant_claim(name_order *o, uint32_t slot)
{
    if (o->pool)
    {
        o->constants[slot] = CONSTANT_GENERATED; o->next_constant = slot + 1;
        return true;
    }
    for (uint32_t j = o->next_constant; j < slot; j++)
    {
        xxbyte_python_object prior;
        if (!o->s->work) return false;
        --o->s->work;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], j, &prior) != XXBYTE_STATUS_OK) return false;
        if (o->constants[j] != CONSTANT_GENERATED && pool_entry(o->s, prior))
        {
            o->c->table_failure = 1; o->c->table_expected = j; o->c->table_actual = slot;
            return false;
        }
    }
    o->constants[slot] = CONSTANT_GENERATED;
    o->next_constant = slot + 1;
    return true;
}
static bool constant(name_order *o, xxbyte_python_object object, unsigned depth)
{
    if (!o->check_constants || o->dead) return true;
    if (depth > 64 || !o->s->work) return false;
    --o->s->work;
    xxbyte_python_object_desc d;
    if (xxbyte_python_object_info(o->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    /* 3.6 folds tuple displays after allocating their operand constants.
     * Reproduce that traversal; later AST folders allocate the tuple first. */
    if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && !o->atomic_constant
        && (d.kind == XXBYTE_PYTHON_OBJECT_TUPLE
            || (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && py_history62_frozen_active(o->s, o->c, object))))
    {
        uint32_t position, saved_limit = o->legacy_limit;
        bool saved_prefix = o->legacy_prefix;
        if (!py_legacy_tuple_order(o->s, o->c, object, o->constants, &position)) return false;
        o->legacy_limit = saved_prefix && saved_limit < position ? saved_limit : position;
        o->legacy_prefix = true;
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET) child = py_history62_frozen_item(o->s, o->c, object, i);
            else if (xxbyte_python_object_child(o->s->file, object, i, &child) != XXBYTE_STATUS_OK) return false;
            if (!child || !constant(o, child, depth + 1)) return false;
        }
        o->legacy_limit = saved_limit;
        o->legacy_prefix = saved_prefix;
    }
    if (o->legacy_prefix)
    {
        /* 3.6 tuple operands: bounded prefix, matched by value. The object
         * index below cannot express either rule. */
        for (uint32_t i = 0; i < o->c->view.metadata.const_count && i < o->legacy_limit; i++)
        {
            xxbyte_python_object value;
            if (!o->s->work) return false;
            --o->s->work;
            if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK) return false;
            if (value == object || (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 6) && py_legacy_constant_match(o->s, value, object)))
            {
                if (!o->constants[i] && !constant_claim(o, i)) return false;
                break;
            }
        }
    }
    else
    {
        uint32_t slot = 0;
        int found = py_shape_constant_slot(o->s, o->c, object, &slot);
        if (found < 0) return false;
        if (found && !py_k68_pool_record(o->pool, slot, o->folded_result)) return false;
        if (found && !o->constants[slot])
        {
            if (o->late_tuples && o->late_tuples[slot])
            {
                /* 3.10-3.13 peephole-folded scalar tuples (function
                 * defaults and constant annotations) are appended as a
                 * suffix in source order. Claim them in that suffix order
                 * without advancing the ordinary first-use cursor. */
                if (slot != o->late_next) return false;
                o->constants[slot] = 1;
                o->late_next = slot + 1;
            }
            else if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && o->c->late_constants && o->c->late_constants[slot])
            {
                /* K68 recovers a complete folded suffix. Appended results
                 * must retain their order as well as their generated operands. */
                if (!o->pool && o->c->late_constants[slot] == 2)
                    for (uint32_t j = 0; j < slot; ++j)
                    {
                        if (!o->s->work) return false;
                        --o->s->work;
                        if (o->c->late_constants[j] == 2 && !o->constants[j]) return false;
                    }
                /* A folded negation still allocates its operand in order. */
                uint32_t operand = py314_negation_operand(o->s, o->c, object);
                if (operand == UINT32_MAX - 1) return false;
                if (operand < o->c->view.metadata.const_count && !o->constants[operand] && !constant_claim(o, operand)) return false;
                o->constants[slot] = 1;
            }
            else
            {
                if (!constant_claim(o, slot)) return false;
                o->generated = true;
            }
        }
    }
    if (!o->atomic_constant && ((d.kind == XXBYTE_PYTHON_OBJECT_TUPLE && o->c->view.mode != XXBYTE_PYTHON_MODE(3, 6))
            || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET))
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(o->s->file, object, i, &child) != XXBYTE_STATUS_OK || !constant(o, child, depth + 1)) return false;
        }
    return true;
}
/* 3.14: claim slot in code-generation order. */
static bool ordered(name_order *o, uint32_t slot)
{
    if (!py_k68_pool_record(o->pool, slot, false)) return false;
    if (!o->pool && o->constants[slot] == CONSTANT_GENERATED) return true;
    if (!constant_claim(o, slot)) return false;
    o->generated = true;
    return true;
}
/* 3.14: a value the code generator emits. The pool keeps it when used or
 * when it is the first constant (slot zero survives constant removal), so a
 * value absent from the pool must not be the first one generated. */
static bool generated(name_order *o, xxbyte_python_object object)
{
    uint32_t slot = py314_pool_find(o->s, o->c, object);
    if (slot == UINT32_MAX - 1) return false;
    if (slot == UINT32_MAX)
    {
        if (!o->generated) return false;
        return true;
    }
    return ordered(o, slot);
}
static bool folded_slot(name_order *o, xxbyte_python_object object, bool set)
{
    uint32_t slot = py314_pool_find(o->s, o->c, object);
    if (slot == UINT32_MAX - 1) return false;
    if (slot != UINT32_MAX && slot != o->static_slot)
    {
        if (!o->pool && !o->constants[slot])
        {
            /* Equal members can collapse to one key even when their folded
             * constants differ (e.g. 0.0 and -0.0). A new fold before a
             * previously emitted set cannot be recovered by repeating its
             * surviving member. */
            if (slot < o->last_set) return false;
            if (set) o->last_set = slot;
        }
        if (!py_k68_pool_record(o->pool, slot, true)) return false;
        /* A folded result is seen for table coverage, but cannot fill a
         * gap in code-generation order. A later generated use of the
         * same key still has to claim the slot in that order. */
        if (!o->constants[slot]) o->constants[slot] = CONSTANT_FOLDED;
    }
    return true;
}
/* 3.14: a printed literal. The flow-graph optimizer folds constant tuples,
 * sets and negations after code generation: their parts are generated in
 * order, the folded value is appended later. */
static bool literal(name_order *o, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (!o->check_constants || o->dead) return true;
    if (depth > 64 || !o->s->work || xxbyte_python_object_info(o->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    --o->s->work;
    bool folded = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE || d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET;
    if (folded)
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(o->s->file, object, i, &child) != XXBYTE_STATUS_OK || !literal(o, child, depth + 1)) return false;
        }
    else if (d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX && (d.real_bits || (d.imag_bits >> 63)))
    {
        /* A folded constant tuple can hold a complex value whose real
         * operand was retained by an earlier constant in the same tuple;
         * the complex itself then has no separate pool slot. */
        if (!d.real_bits || (d.imag_bits >> 63) || !o->generated
            || py314_pool_find(o->s, o->c, object) != UINT32_MAX) return false;
        return true;
    }
    else if (d.kind == XXBYTE_PYTHON_OBJECT_CODE || d.kind == XXBYTE_PYTHON_OBJECT_SLICE) return constant(o, object, depth);
    else if (py314_negative(o->s, object))
    {
        uint32_t operand = py314_negation_operand(o->s, o->c, object);
        if (operand == UINT32_MAX - 1) return false;
        if (operand == UINT32_MAX)
        {
            /* The positive operand was generated and folded away. That is
             * valid for the first slot zero constant as well; later slots
             * still require a generated predecessor. */
            if (!o->generated)
            {
                uint32_t slot = py314_pool_find(o->s, o->c, object);
                if (slot == UINT32_MAX - 1 || slot != 0) return false;
            }
        }
        else if (!ordered(o, operand)) return false;
        o->generated = true;
        folded = true;
    }
    else return generated(o, object);
    return folded_slot(o, object, d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET);
}
/* Marshal discards the display order. CPython 3.14 allocates operands
 * during code generation and appends folded values (negations and
 * tuples) later. Both sequences must retain their first-use order,
 * even when a member survives in just one of them. */
typedef struct set_use314
{
    struct set_use314 *next;
    uint32_t slot;
    bool folded;
} set_use314;
typedef struct set_member314
{
    py_expr *item;
    set_use314 *uses;
    size_t index;
    bool leading;
} set_member314;

static bool record_set_use314(name_order *o, set_member314 *member, uint32_t slot, bool folded)
{
    if (slot == UINT32_MAX - 1) return false;
    if (slot == UINT32_MAX || o->constants[slot]) return true;
    set_use314 *use = xdc_arena_alloc(&o->s->arena, sizeof(*use));
    if (!use) return false;
    use->next = member->uses;
    use->slot = slot;
    use->folded = folded;
    member->uses = use;
    return true;
}

/* Prepend uses in reverse traversal order so a tuple follows its parts. */
static bool member_slots314(name_order *o, set_member314 *member, xxbyte_python_object object, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (depth > 64 || !o->s->work || xxbyte_python_object_info(o->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
    --o->s->work;
    uint32_t slot = py314_pool_find(o->s, o->c, object);
    bool tuple = d.kind == XXBYTE_PYTHON_OBJECT_TUPLE;
    bool negative = !tuple && py314_negative(o->s, object);
    if (slot != o->static_slot && !record_set_use314(o, member, slot, tuple || negative)) return false;
    if (tuple)
    {
        for (uint32_t i = d.count; i; --i)
        {
            xxbyte_python_object child;
            if (xxbyte_python_object_child(o->s->file, object, i - 1, &child) != XXBYTE_STATUS_OK
                || !member_slots314(o, member, child, depth + 1)) return false;
        }
        return true;
    }
    if (negative)
    {
        slot = py314_negation_operand(o->s, o->c, object);
        if (!record_set_use314(o, member, slot, false)) return false;
    }
    member->leading = slot == 0;
    return true;
}

static int use_order314(const void *a, const void *b)
{
    const set_use314 *x = *(set_use314 *const *)a, *y = *(set_use314 *const *)b;
    return (x->slot > y->slot) - (x->slot < y->slot);
}

static int member_order314(const void *a, const void *b)
{
    const set_member314 *x = a, *y = b;
    uint32_t i = x->uses ? x->uses->slot : UINT32_MAX;
    uint32_t j = y->uses ? y->uses->slot : UINT32_MAX;
    if (i != j) return i < j ? -1 : 1;
    return (x->index > y->index) - (x->index < y->index);
}

static bool set_display314(name_order *o, py_expr *e, unsigned depth)
{
    if (!o->check_constants || o->dead) return true;
    size_t n = 0;
    while (n < e->count && e->items[n]->kind == PE_CONST && (e->items[n]->flags & 0x800)) ++n;
    if (!n || n > PY_MAX_OPS) return false;
    set_member314 *members = xdc_arena_alloc(&o->s->arena, n * sizeof(*members));
    if (!members) return false;
    size_t count = 0;
    for (size_t i = 0; i < n; ++i)
    {
        members[i].item = e->items[i];
        members[i].index = i;
        members[i].uses = NULL;
        /* Empty tuples fold without generating a scalar operand. */
        members[i].leading = true;
        if (!member_slots314(o, members + i, e->items[i]->object, depth + 1)) return false;
        for (set_use314 *u = members[i].uses; u; u = u->next) ++count;
    }
    if (count)
    {
        /* Assign consecutive ranks per sequence, sharing a rank for
         * repeated uses. Sorting members is only a fast path for flat sets. */
        set_use314 **uses = xdc_arena_alloc(&o->s->arena, count * sizeof(*uses));
        if (!uses) return false;
        size_t k = 0;
        for (size_t i = 0; i < n; ++i)
            for (set_use314 *u = members[i].uses; u; u = u->next) uses[k++] = u;
        qsort(uses, count, sizeof(*uses), use_order314);
        uint32_t rank[2] = {0, 0}, last = UINT32_MAX;
        for (size_t i = 0; i < count; ++i)
        {
            set_use314 *u = uses[i];
            if (last != u->slot) ++rank[u->folded];
            last = u->slot;
            u->slot = rank[u->folded];
        }
        qsort(members, n, sizeof(*members), member_order314);
    }
    /* A member can go next if it consumes a prefix of each remaining
     * sequence. Earlier ranks have already been generated and are free
     * to reuse. Commit the order only after the normal literal walk. */
    uint32_t seen[2] = {0, 0};
    for (size_t i = 0; i < n; ++i)
    {
        size_t j = i;
        for (; j < n; ++j)
        {
            if (!o->s->work) return false;
            --o->s->work;
            if (!o->generated && !members[j].leading) continue;
            uint32_t trial[2] = {seen[0], seen[1]};
            set_use314 *u = members[j].uses;
            for (; u; u = u->next)
            {
                if (!o->s->work) return false;
                --o->s->work;
                if (u->slot > trial[u->folded] + 1) break;
                if (u->slot > trial[u->folded]) ++trial[u->folded];
            }
            if (u) continue;
            seen[0] = trial[0];
            seen[1] = trial[1];
            break;
        }
        if (j == n || !literal(o, members[j].item->object, depth + 1)) return false;
        if (j != i)
        {
            set_member314 next = members[j];
            memmove(members + i + 1, members + i, (j - i) * sizeof(*members));
            members[i] = next;
        }
    }
    for (size_t i = 0; i < n; ++i) e->items[i] = members[i].item;
    return folded_slot(o, e->object, true);
}
/* 3.14: a with statement's exit call loads None (also the await after
 * __aenter__); the code generator allocates it where the exit is emitted. */
static bool with_none(name_order *o)
{
    if ((!py_k53_with_none_mode(o->c) && (o->legacy || !py_k78_handler_none(o->c))) || !o->check_constants || o->dead) return true;
    for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
    {
        xxbyte_python_object value;
        xxbyte_python_object_desc d;
        if (!o->s->work) return false;
        --o->s->work;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
        {
            if (py_k78_handler_none(o->c) && !o->constants[i]) py_legacy_test_lines_mark(o->c);
            return ordered(o, i);
        }
    }
    return false;
}
/* 3.14: a generated True or False constant (always retained when used). */
static bool bool_constant(name_order *o, bool value)
{
    for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!o->s->work) return false;
        --o->s->work;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(o->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == (value ? XXBYTE_PYTHON_OBJECT_TRUE : XXBYTE_PYTHON_OBJECT_FALSE)) return ordered(o, i);
    }
    return false;
}
/* 3.14: a return of a literal unwinds the with exits before loading it. */
static bool literal_return(py_source *s, const py_stmt *st)
{
    xxbyte_python_object_desc d;
    const py_expr *e = st->a;
    if (st->kind != PS_RETURN || !e || e->kind == PE_SMALL_INT) return true;
    if (e->kind == PE_NAME) return (e->flags & 1) != 0;
    return e->kind == PE_CONST && !(e->flags & 0x800) && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK
        && d.kind != XXBYTE_PYTHON_OBJECT_TUPLE && d.kind != XXBYTE_PYTHON_OBJECT_FROZENSET && d.kind != XXBYTE_PYTHON_OBJECT_SLICE
        && d.kind != XXBYTE_PYTHON_OBJECT_CODE && !py314_negative(s, e->object)
        && !(d.kind == XXBYTE_PYTHON_OBJECT_COMPLEX && (d.real_bits || (d.imag_bits >> 63)));
}
static bool local(name_order *o, py_expr *e)
{
    uint32_t index = e->arg;
    if (!(e->flags & 0x200) || index >= o->c->view.metadata.fast_count || !(o->c->kinds[index] & 32)) return true;
    if (!o->locals[index])
    {
        if (index != o->next_local)
        {
            o->c->table_failure = 3; o->c->table_expected = o->next_local; o->c->table_actual = index;
            return false;
        }
        o->locals[index] = 1;
        ++o->next_local;
    }
    return true;
}
static bool note(name_order *o, const char *name)
{
    uint32_t count = o->c->view.metadata.name_count;
    /* co_names entries are distinct. Try the expected slot first so a
       sequence of definitions only visits each new name once. */
    for (uint32_t step = 0; step < count; ++step)
    {
        uint32_t i = step;
        if (o->next < count) i = step == 0 ? o->next : step <= o->next ? step - 1 : step;
        if (!o->s->work) return false;
        --o->s->work;
        xxbyte_python_object object;
        const char *text;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_NAMES], i, &object) != XXBYTE_STATUS_OK
            || !(text = py_text(o->s, object, false))) return false;
        if (!strcmp(text, name))
        {
            if (!o->seen[i])
            {
                if (i != o->next)
                {
                    o->c->table_failure = 2; o->c->table_expected = o->next; o->c->table_actual = i;
                    return false;
                }
                o->seen[i] = 1;
                ++o->next;
            }
            return true;
        }
    }
    return false;
}
static bool expr(name_order *, py_expr *, unsigned);
static bool defaults(name_order *o, py_expr *e, unsigned depth)
{
    xxbyte_python_object_desc d;
    if (e && o->check_constants && e->kind == PE_CONST && o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 14)) return literal(o, e->object, depth);
    if (!e || !o->check_constants || e->kind != PE_CONST
        || xxbyte_python_object_info(o->s->file, e->object, &d) != XXBYTE_STATUS_OK
        || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE) return expr(o, e, depth);
    /* Constant default tuples are assembled after code generation. Their
     * pool slot may follow later definitions, although their source elements
     * are visited before this definition's code constant. */
    for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
    {
        xxbyte_python_object value;
        if (!o->s->work) return false;
        --o->s->work;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK) return false;
        if (value == e->object)
        {
            if (o->late_tuples && o->late_tuples[i] && !o->constants[i])
            {
                if (i != o->late_next) return false;
                o->late_next = i + 1;
            }
            o->constants[i] = 1;
        }
    }
    for (uint32_t i = 0; i < d.count; i++)
    {
        xxbyte_python_object child;
        if (xxbyte_python_object_child(o->s->file, e->object, i, &child) != XXBYTE_STATUS_OK
            || !constant(o, child, depth + 1)) return false;
    }
    return true;
}
static bool keyword_defaults(name_order *o, py_expr *e, unsigned depth)
{
    if (!e || e->kind != PE_DICT || !e->object) return expr(o, e, depth);
    /* Keyword parameter names are compiler keys, not source string literals.
     * BUILD_CONST_KEY_MAP allocates their tuple after the default values. */
    for (size_t i = 1; i < e->count; i += 2)
        if (!expr(o, e->items[i], depth + 1)) return false;
    bool saved = o->atomic_constant;
    o->atomic_constant = true;
    bool ok = constant(o, e->object, depth + 1);
    o->atomic_constant = saved;
    return ok;
}
/* Pre-3.10 function annotations arrive as a flat key/value tuple after the
 * legacy dictionary validation. The compiler evaluates annotation values in
 * signature order and then allocates one generated tuple of key names for
 * BUILD_CONST_KEY_MAP; the individual key strings are not source literals. */
static bool annotation_values(name_order *o, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 10) || !o->check_constants
        || e->kind != PE_TUPLE || !e->items || (e->count & 1) || !e->count)
        return defaults(o, e, depth);
    size_t keys = e->count / 2;
    for (size_t i = 0; i < keys; ++i)
    {
        py_expr *key = e->items[i * 2];
        if (!key || key->kind != PE_CONST || !py_text(o->s, key->object, false)) return false;
    }
    for (size_t i = 0; i < keys; ++i)
        if (!expr(o, e->items[i * 2 + 1], depth + 1)) return false;
    for (uint32_t slot = 0; slot < o->c->view.metadata.const_count; ++slot)
    {
        xxbyte_python_object value;
        xxbyte_python_object_desc d;
        if (!o->s->work) return false;
        --o->s->work;
        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &value) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count != keys) continue;
        bool match = true;
        for (uint32_t i = 0; i < d.count && match; ++i)
        {
            xxbyte_python_object child;
            xxbyte_python_object_desc cd;
            const char *want = py_text(o->s, e->items[i * 2]->object, false), *got;
            if (xxbyte_python_object_child(o->s->file, value, i, &child) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(o->s->file, child, &cd) != XXBYTE_STATUS_OK) return false;
            got = cd.kind == XXBYTE_PYTHON_OBJECT_STR ? py_text(o->s, child, false) : NULL;
            if (!got || !want || strcmp(got, want)) match = false;
        }
        if (!match) continue;
        if (!o->constants[slot] && !constant_claim(o, slot)) return false;
        return true;
    }
    return false;
}
static bool pattern_keys(name_order *o, py_expr *e, unsigned depth)
{
    if (!e || e->kind != PE_CONST) return expr(o, e, depth);
    /* A match key tuple is compiler-built from scalar source keys. Unlike
     * a folded expression tuple, its keys retain independent pool slots. */
    bool saved = o->atomic_constant;
    o->atomic_constant = false;
    bool ok = constant(o, e->object, depth);
    o->atomic_constant = saved;
    return ok;
}
/* A 3.10-3.13 folded positional tuple of an expanded call is printed as its
 * separate positional arguments. Its original constant slot is a trailing
 * peephole-folded tuple, not a source literal at the call position. */
static bool expanded_call_tuple(const py_expr *e)
{
    return e && e->kind == PE_TUPLE && (e->flags & 2) && e->object;
}
static bool table_expression(void *context, py_expr *e, unsigned depth)
{
    return expr((name_order *)context, e, depth);
}
static bool table_constant(void *context, xxbyte_python_object object, unsigned depth)
{
    name_order *o = (name_order *)context;
    bool saved = o->atomic_constant;
    o->atomic_constant = true;
    bool ok = constant(o, object, depth);
    o->atomic_constant = saved;
    return ok;
}
static bool expr(name_order *o, py_expr *e, unsigned depth)
{
    if (!e) return true;
    if (depth > 100 || !o->s->work) return false;
    --o->s->work;
    if (o->pattern && e->kind == PE_CONDITIONAL) /* K95: a fold an earlier pass left in a pattern */
    {
        py_reason(o->c->result, NULL, "retained scalar constant has no spelling inside a match pattern");
        return false;
    }
    if (!py_tables_call(o->s, o->c, e)) return false;
    py_table_visitor visitor = {o, table_expression, table_constant};
    int history = o->legacy ? 0 : py_tables_expression(o->s, o->c, e, depth, &visitor);
    if (history) return history > 0;
    if (expanded_call_tuple(e) && o->check_constants && !o->dead && o->late_tuples)
    {
        /* The tuple slot belongs to the trailing folded suffix; the separate
         * positional arguments below are the actual source constants. A
         * folded call can also reuse a later literal tuple's constant slot,
         * which is claimed by that literal at its own source position. */
        uint32_t slot = 0;
        int found = py_shape_constant_slot(o->s, o->c, e->object, &slot);
        if (found < 0) return false;
        if (found > 0 && slot < o->c->view.metadata.const_count && o->late_tuples[slot])
        {
            if (!o->constants[slot])
            {
                if (slot != o->late_next) return false;
                o->constants[slot] = 1;
                o->late_next = slot + 1;
            }
        }
    }
    if (o->check_constants && (e->kind == PE_LIST || e->kind == PE_SET || e->kind == PE_TUPLE) && (e->flags & 0x400)) return false;
    if ((e->kind == PE_LIST || e->kind == PE_SET || e->kind == PE_TUPLE) && e->object && !expanded_call_tuple(e))
    {
        if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && e->kind == PE_SET)
        {
            if (!set_display314(o, e, depth)) return false;
        }
        else if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
        {
            /* The 3.14 folder retains any display members used by later
             * expressions. Generate those members before marking the late
             * tuple; synthetic member nodes below carry no second use. */
            if (!literal(o, e->object, depth)) return false;
        }
        else
        {
        /* A folded display has one pool slot. Its synthetic member nodes do
         * not advance scalar first-use order at their later, separate slots. */
        bool saved = o->atomic_constant;
        o->atomic_constant = saved || o->c->view.mode != XXBYTE_PYTHON_MODE(3, 6);
        bool ok = constant(o, e->object, depth);
        o->atomic_constant = saved;
        if (!ok) return false;
        }
    }
    switch (e->kind)
    {
    case PE_COMPREHENSION:
    {
        py_comp_clause *cl = e->clauses;
        if (!cl || cl->filter) return false;
        if (e->flags & 1)
            return constant(o, o->s->codes[e->code].view.object, depth + 1)
                && (!e->object || constant(o, e->object, depth + 1)) && expr(o, cl->value, depth + 1);
        if (!expr(o, cl->value, depth + 1)) return false;
        for (; cl; cl = cl->next)
        {
            /* As in PS_FOR, GET_ANEXT's SEND consumes None before binding
             * the target or visiting any filter and element constants. */
            if (cl->asynchronous && !o->legacy && o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
            {
                if ((cl != e->clauses && !expr(o, cl->value, depth + 1)) || !with_none(o) || !expr(o, cl->target, depth + 1)) return false;
            }
            else if (!expr(o, cl->target, depth + 1) || (cl != e->clauses && !expr(o, cl->value, depth + 1))) return false;
        }
        return expr(o, e->a, depth + 1) && expr(o, e->b, depth + 1);
    }
    case PE_FOLDED314:
        if (o->c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || !o->c->release314 || (!o->c->release314->folded && e->flags != PY_K59_FOLDED) || !e->a) return false;
        if (!expr(o, e->a, depth + 1) || !py_k68_pool_wrapped(o->pool, e)) return false;
        {
            bool saved = o->folded_result;
            o->folded_result = true;
            bool ok = constant(o, e->object, depth + 1);
            o->folded_result = saved;
            return ok;
        }
    case PE_CONST:
    {
        /* A folded literal owns one pool slot. Its elements can have later
         * scalar slots allocated by independent source expressions. */
        /* An import fromlist is one generated tuple, not a folded literal. */
        if (o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && !o->atomic_constant) return (e->flags & 0x800) || literal(o, e->object, depth);
        if (!o->legacy && o->check_constants && !o->dead && !(e->flags & 0x800) && o->c->table_seeds)
        {
            if (!py_tables_bridge(o->s, o->c, e, o->constants)) return false;
            if (e->kind != PE_CONST && o->pattern)
            {
                py_reason(o->c->result, NULL, "retained scalar constant has no spelling inside a match pattern"); /* K86 */
                return false;
            }
            if (e->kind != PE_CONST) return expr(o, e, depth + 1);
        }
        bool saved = o->atomic_constant;
        o->atomic_constant = saved || o->c->view.mode != XXBYTE_PYTHON_MODE(3, 6);
        bool ok = (e->flags & 0x800) || constant(o, e->object, depth);
        o->atomic_constant = saved;
        return ok;
    }
    case PE_DICT:
        if (e->object && o->map_keys)
        {
            xxbyte_python_object_desc keys;
            if (xxbyte_python_object_info(o->s->file, e->object, &keys) != XXBYTE_STATUS_OK
                || keys.kind != XXBYTE_PYTHON_OBJECT_TUPLE || e->count % 2 || keys.count > e->count / 2) return false;
            /* BUILD_CONST_KEY_MAP allocates its key tuple after the values.
             * Later unpacked fragments retain their following source order. */
            for (size_t i = 0; i < keys.count; i++) if (!expr(o, e->items[2 * i + 1], depth + 1)) return false;
            bool saved = o->atomic_constant;
            o->atomic_constant = true;
            bool ok = constant(o, e->object, depth + 1);
            o->atomic_constant = saved;
            if (!ok) return false;
            for (size_t i = (size_t)keys.count * 2; i < e->count; i++) if (!expr(o, e->items[i], depth + 1)) return false;
            return true;
        }
        for (size_t i = 0; i < e->count; i++) if (!expr(o, e->items[i], depth + 1)) return false;
        return true;
    case PE_SLICE:
    {
        /* Omitted slice endpoints still allocate None in source order. */
        py_expr *parts[3] = {e->a, e->b, e->c};
        unsigned count = e->arg == 3 ? 3 : 2;
        for (unsigned part = 0; part < count; part++)
        {
            if (parts[part])
            {
                if (!expr(o, parts[part], depth + 1)) return false;
            }
            else if (o->check_constants)
                for (uint32_t slot = 0; slot < o->c->view.metadata.const_count; slot++)
                {
                    xxbyte_python_object object;
                    xxbyte_python_object_desc d;
                    if (!o->s->work) return false;
                    --o->s->work;
                    if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
                        || xxbyte_python_object_info(o->s->file, object, &d) != XXBYTE_STATUS_OK) return false;
                    if (d.kind == XXBYTE_PYTHON_OBJECT_NONE && !constant(o, object, depth + 1)) return false;
                }
        }
        return true;
    }
    case PE_ANNOTATION: return true; /* Its names and constants belong to the annotation code. */
    case PE_K91_LITERAL: /* K91: generated, then removed; never the first generated constant. */
        return o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && (!o->check_constants || o->dead || o->generated);
    case PE_SMALL_INT:
    {
        if (o->c->view.mode != XXBYTE_PYTHON_MODE(3, 14)) return false;
        uint32_t slot = py314_small_index(o->s, o->c, e->arg);
        xxbyte_python_object object;
        if (o->c->result->reason[0]) return false;
        if (slot != UINT32_MAX && slot && !o->pool && e->first_op < o->c->norm.count
            && o->c->norm.ops[e->first_op].id == XXBYTE_PYTHON_ID_LOAD_SMALL_INT)
        {
            bool referenced = false;
            for (size_t pc = 0; pc < o->c->norm.count; ++pc)
            {
                if (!o->s->work) return false;
                --o->s->work;
                const py_op *p = o->c->norm.ops + pc;
                if (p->id == XXBYTE_PYTHON_ID_LOAD_CONST && p->arg == slot) referenced = true;
            }
            if (!referenced) return false;
        }
        /* An unretained small integer must not be the first generated constant. */
        if (slot == UINT32_MAX && o->check_constants && !o->dead && !o->generated) return false;
        if (slot == UINT32_MAX && o->check_constants && !o->dead) o->generated = true;
        return slot == UINT32_MAX || (xxbyte_python_object_child(o->s->file,
            o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) == XXBYTE_STATUS_OK && constant(o, object, depth));
    }
    case PE_NULL: case PE_CLOSURE: case PE_BUILD_CLASS: case PE_ASSERT_ERROR: return true;
    case PE_NAME:
        /* 3.14: a keyword constant (e.g. a "while True" test) is generated even
         * when no load survives; it must not displace the retained slot zero. */
        if (o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && o->check_constants && !o->dead && (e->flags & 1) && !(e->flags & PY_EXPR_FOLDED_DEAD_TEST)
            && (!strcmp(e->text, "True") || !strcmp(e->text, "False") || !strcmp(e->text, "None")))
        {
            xxbyte_python_object_kind kind = e->text[0] == 'T' ? XXBYTE_PYTHON_OBJECT_TRUE
                : e->text[0] == 'F' ? XXBYTE_PYTHON_OBJECT_FALSE : XXBYTE_PYTHON_OBJECT_NONE;
            uint32_t slot = UINT32_MAX;
            for (uint32_t i = 0; i < o->c->view.metadata.const_count && slot == UINT32_MAX; i++)
            {
                xxbyte_python_object value;
                xxbyte_python_object_desc d;
                if (!o->s->work) return false;
                --o->s->work;
                if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind == kind) slot = i;
            }
            if (slot == UINT32_MAX ? !o->generated : !ordered(o, slot)) return false;
            o->generated = true;
        }
        bool keyword_constant = o->check_constants && (e->flags & 1) && !(e->flags & PY_EXPR_FOLDED_DEAD_TEST)
            && (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 12) || o->c->view.mode == XXBYTE_PYTHON_MODE(3, 13))
            && e->text && (!strcmp(e->text, "True") || !strcmp(e->text, "False") || !strcmp(e->text, "1"));
        if (keyword_constant || (o->check_constants && (e->flags & 1) && !(e->flags & PY_EXPR_FOLDED_DEAD_TEST) && !strcmp(e->text, "None")))
            for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
            {
                xxbyte_python_object value;
                xxbyte_python_object_desc d;
                if (!o->s->work) return false;
                --o->s->work;
                if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
                bool match = false;
                if (keyword_constant)
                {
                    if (!strcmp(e->text, "True")) match = d.kind == XXBYTE_PYTHON_OBJECT_TRUE;
                    else if (!strcmp(e->text, "False")) match = d.kind == XXBYTE_PYTHON_OBJECT_FALSE;
                    else match = (d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
                        && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == 1;
                }
                else match = d.kind == XXBYTE_PYTHON_OBJECT_NONE;
                if (match && !constant(o, value, depth + 1)) return false;
            }
        return (!(e->flags & 0x100) || note(o, e->text)) && local(o, e);
    case PE_ATTR: return expr(o, e->a, depth + 1) && note(o, e->text);
    case PE_FUNCTION:
        if (e->type_scope) return defaults(o, e->a, depth + 1) && keyword_defaults(o, e->b, depth + 1)
            && constant(o, o->s->codes[e->type_scope - 1].view.object, depth + 1);
        return defaults(o, e->a, depth + 1) && keyword_defaults(o, e->b, depth + 1)
            && (((o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !e->deferred_annotations)
                    || o->c->view.mode <= XXBYTE_PYTHON_MODE(3, 13))
                ? annotation_values(o, e->deferred_annotations ? e->deferred_annotations : e->c, depth + 1)
                : expr(o, e->deferred_annotations ? e->deferred_annotations : e->c, depth + 1))
            && constant(o, o->s->codes[e->code].view.object, depth + 1)
            && (!e->object || constant(o, e->object, depth + 1));
    case PE_TYPE_ALIAS:
        if (e->type_scope) return constant(o, o->s->codes[e->type_scope - 1].view.object, depth + 1);
        if (!constant(o, e->object, depth + 1)) return false;
        if (o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && o->check_constants && !o->dead && !e->type_params)
        {
            /* A non-generic alias emits its compiler-generated None parameter
             * before the hidden helper's default tuple and code object. */
            for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
            {
                xxbyte_python_object value;
                xxbyte_python_object_desc d;
                if (!o->s->work) return false;
                --o->s->work;
                if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind == XXBYTE_PYTHON_OBJECT_NONE)
                {
                    if (!constant(o, value, depth + 1)) return false;
                    break;
                }
            }
        }
        return expr(o, e->a, depth + 1);
    case PE_CLASS:
        if (e->type_scope) return constant(o, o->s->codes[e->type_scope - 1].view.object, depth + 1);
        return expr(o, e->a, depth + 1);
    case PE_PATTERN:
        if (e->object && !constant(o, e->object, depth + 1)) return false;
        if (!e->object && e->table_literal && !expr(o, e->table_literal, depth + 1)) return false;
        if (e->b && e->b->kind == PE_CONST && o->check_constants)
        {
            /* Match key/keyword tuples are assembled by the compiler after
             * allocating their source literals. Mark that delayed tuple slot
             * without advancing past source literals or extraction indexes. */
            for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
            {
                xxbyte_python_object value;
                if (!o->s->work) return false;
                --o->s->work;
                if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK) return false;
                if (value == e->b->object)
                {
                    o->constants[i] = 1;
                    /* 3.14 emits the key tuple as one generated literal before
                     * pattern length checks or small integer case bodies. */
                    if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14)) o->generated = true;
                }
            }
        }
        if (e->arg == 3)
        {
            if (!pattern_keys(o, e->b, depth + 1)) return false;
            for (size_t i = 0; i < e->count; i++)
                if ((e->type_params && !expr(o, e->type_params->items[i], depth + 1))
                    || !expr(o, e->items[i], depth + 1)) return false;
            return expr(o, e->a, depth + 1) && expr(o, e->c, depth + 1);
        }
        if (!expr(o, e->a, depth + 1) || !pattern_keys(o, e->b, depth + 1)) return false;
        for (size_t i = 0; i < e->count; i++)
            if ((e->type_params && !expr(o, e->type_params->items[i], depth + 1))
                || !expr(o, e->items[i], depth + 1)) return false;
        return expr(o, e->c, depth + 1);
    case PE_GENEXPR: return expr(o, e->a, depth + 1) && expr(o, e->b, depth + 1);
    case PE_CALL:
    {
        int fast = py314_fast_call(o->s, o->c, e);
        if (fast < 0) return false;
        if (!expr(o, e->a, depth + 1) || !expr(o, e->b, depth + 1) || !expr(o, e->c, depth + 1)) return false;
        for (size_t i = 0; i < e->count; i++)
        {
            /* K42: 3.10-3.13 fold the empty positional tuple of a keyword-only
             * expanded call after code generation; py_fold_call proved it is
             * the last pool slot, so it claims no source position here. */
            int late = py_k42_late_empty_tuple(o->s, o->c, e, i, o->constants, o->late_tuples, &o->late_next);
            if (late < 0) return false;
            if (late) continue;
            if (!expr(o, e->items[i], depth + 1)) return false;
        }
        /* 3.14 all/any fast path: the inlined loop loads False then True (all)
         * or True then False (any) before the slow path's call. */
        if (fast >= 3 && o->check_constants && !o->dead
            && (!bool_constant(o, fast == 4) || !bool_constant(o, fast == 3))) return false;
        if (!e->object) return true;
        {
            /* CALL_FUNCTION_KW/CALL_KW key names are compiler-generated. */
            bool saved = o->atomic_constant;
            o->atomic_constant = true;
            bool ok = constant(o, e->object, depth + 1);
            o->atomic_constant = saved;
            return ok;
        }
    }
    case PE_WALRUS: return expr(o, e->b, depth + 1) && expr(o, e->a, depth + 1);
    case PE_AWAIT: case PE_YIELD_FROM: /* K91: 3.14 generates the None sent to the awaitable or subiterator here. */
        if (!expr(o, e->a, depth + 1) || !expr(o, e->b, depth + 1) || !expr(o, e->c, depth + 1)) return false;
        for (size_t i = 0; i < e->count; i++) if (!expr(o, e->items[i], depth + 1)) return false;
        return o->legacy || o->c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || with_none(o);
    default:
        if (!expr(o, e->a, depth + 1) || !expr(o, e->b, depth + 1) || !expr(o, e->c, depth + 1)) return false;
        for (size_t i = 0; i < e->count; i++) if (!expr(o, e->items[i], depth + 1)) return false;
        return true;
    }
}
static bool suite(name_order *o, py_stmt *st, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!o->s->work) return false;
        --o->s->work;
        if (st->kind == PS_RETURN && !st->a && o->pool && !with_none(o)) return false;
        if (st->kind == PS_RETURN && (st->flags & PY_ALLOCATION_RETURN))
        {
            o->deferred_none = st->a->object;
            continue;
        }
        switch (st->kind)
        {
        case PS_ASSERT:
            if (!expr(o, st->a, depth + 1)
                || (o->c->view.mode < XXBYTE_PYTHON_MODE(3, 9) && !note(o, "AssertionError"))
                || !expr(o, st->b, depth + 1)) return false;
            break;
        case PS_WITH:
            if (py_k53_with_none_mode(o->c)) /* K53: also 3.10-3.13 */
            {
                if (!expr(o, st->a, depth + 1) || ((st->flags & 1) && !with_none(o)) || !expr(o, st->b, depth + 1)) return false;
                ++o->with_depth, ++o->with_loop;
                bool body = suite(o, st->body, depth + 1);
                --o->with_depth, --o->with_loop;
                if (!body || !with_none(o)) return false;
                break;
            }
            if (!expr(o, st->a, depth + 1) || !expr(o, st->b, depth + 1) || !suite(o, st->body, depth + 1)) return false;
            if (py_k78_cleanup_none(o->c) && !with_none(o)) return false;
            break;
        case PS_FINALLY:
        {
            if (py_k70_finally_first(o->c) && !suite(o, st->orelse, depth + 1)) return false;
            py_stmt *saved = o->pending_finally;
            o->pending_finally = st->orelse;
            /* 3.11-3.13 defer a constant return value across the inlined
             * finally copy: the finally suite allocates its constants before
             * the return literal. Walk that trailing return after the suite. */
            if ((st->flags & PY_DEFERRED_RETURN_CONST) && st->body && st->orelse)
            {
                py_stmt *last = st->body, *prior = NULL;
                while (last->next)
                {
                    if (!o->s->work) return false;
                    --o->s->work;
                    prior = last;
                    last = last->next;
                }
                if (last->kind == PS_RETURN && last->a && last->a->kind == PE_CONST)
                {
                    if (prior) { prior->next = NULL; bool ok = suite(o, st->body, depth + 1); prior->next = last; if (!ok) return false; }
                    o->pending_finally = saved;
                    if (!suite(o, st->orelse, depth + 1)) return false;
                    o->pending_finally = st->orelse;
                    if (!suite(o, last, depth + 1)) return false;
                    o->pending_finally = saved;
                    if (py_k78_cleanup_none(o->c) && !with_none(o)) return false;
                    break;
                }
            }
            if (!suite(o, st->body, depth + 1)) return false;
            o->pending_finally = saved;
            if (py_k78_cleanup_none(o->c) && !with_none(o)) return false;
            if (!py_k70_finally_first(o->c) && !suite(o, st->orelse, depth + 1)) return false;
            break;
        }
        case PS_TRY:
        {
            py_stmt *deferred_try_return[64];
            size_t deferred_try_count = 0;
            bool defer_try_finally = st->finalbody && o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 11)
                && o->c->view.mode <= XXBYTE_PYTHON_MODE(3, 13) && !(st->flags & 2);
            /* Returning through a copied finally allocates its names
             * before the handler, at the end of the protected body. */
            bool pending = st->finalbody && o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 9) && py_pending_finally(o->c);
            if (py_k70_finally_first(o->c) && !suite(o, st->finalbody, depth + 1)) return false;
            if (!suite(o, st->body, depth + 1)) return false;
            if (pending && !suite(o, st->finalbody, depth + 1)) return false;
            if (!(st->flags & 2) && o->c->view.mode >= XXBYTE_PYTHON_MODE(3, 11) && !suite(o, st->orelse, depth + 1)) return false;
            for (py_handler *h = st->handlers; h; h = h->next)
            {
                if (!expr(o, h->type, depth + 1) || !expr(o, h->name, depth + 1)) return false;
                /* K53: a named handler's cleanup ("name = None; del name") loads None
                 * after the body, or where a return/break/continue unwinds it. */
                bool named = h->name && !(st->flags & 2) && o->k53_handlers;
                if (named) ++o->handler_depth, ++o->handler_loop;
                bool detached = false;
                py_stmt *last_stmt = NULL, *prior_stmt = NULL;
                if (defer_try_finally && h->body && deferred_try_count < 64)
                {
                    last_stmt = h->body;
                    while (last_stmt->next)
                    {
                        if (!o->s->work) return false;
                        --o->s->work;
                        prior_stmt = last_stmt;
                        last_stmt = last_stmt->next;
                    }
                    if (last_stmt->kind == PS_RETURN && last_stmt->a && last_stmt->a->kind == PE_CONST)
                    {
                        detached = true;
                        deferred_try_return[deferred_try_count] = last_stmt;
                        ++deferred_try_count;
                        if (prior_stmt) prior_stmt->next = NULL;
                    }
                }
                bool handled;
                if (detached && !prior_stmt) handled = true;
                else handled = suite(o, detached ? h->body : h->body, depth + 1);
                if (detached && prior_stmt) prior_stmt->next = last_stmt;
                if (named) --o->handler_depth, --o->handler_loop;
                if (!handled || ((named || (h->name && py_k78_handler_none(o->c))) && !with_none(o))) return false;
                if ((st->flags & 2) && h->name)
                    for (uint32_t i = 0; i < o->c->view.metadata.const_count; i++)
                    {
                        xxbyte_python_object value;
                        xxbyte_python_object_desc d;
                        if (!o->s->work) return false;
                        --o->s->work;
                        if (xxbyte_python_object_child(o->s->file, o->c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &value) != XXBYTE_STATUS_OK
                            || xxbyte_python_object_info(o->s->file, value, &d) != XXBYTE_STATUS_OK) return false;
                        if (d.kind == XXBYTE_PYTHON_OBJECT_NONE && !constant(o, value, depth + 1)) return false;
                    }
            }
            if (((st->flags & 2) || o->c->view.mode < XXBYTE_PYTHON_MODE(3, 11)) && !suite(o, st->orelse, depth + 1)) return false;
            if (st->finalbody && py_k78_cleanup_none(o->c) && !with_none(o)) return false;
            if (!pending && !py_k70_finally_first(o->c) && !suite(o, st->finalbody, depth + 1)) return false;
            for (size_t di = 0; di < deferred_try_count; di++)
                if (!suite(o, deferred_try_return[di], depth + 1)) return false;
            break;
        }
        case PS_DEF:
            for (size_t i = st->b->count; i > 0; i--) if (!expr(o, st->b->items[i - 1], depth + 1)) return false;
            if (!expr(o, st->b, depth + 1) || !expr(o, st->a, depth + 1)) return false;
            break;
        case PS_TYPE_ALIAS:
        case PS_ASSIGN:
            if (!expr(o, st->b, depth + 1) || !expr(o, st->a, depth + 1)) return false;
            break;
        case PS_ANNOTATE:
            if (st->c && (!expr(o, st->c, depth + 1) || !expr(o, st->a, depth + 1))) return false;
            /* 3.14: the annotation lives in __annotate__; no __annotations__ store. */
            if (st->b && st->b->kind == PE_ANNOTATION && o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14))
            {
                if (o->c->release314 && o->c->release314->module_annotations)
                {
                    uint32_t slot = py314_small_index(o->s, o->c, st->b->arg);
                    if (o->c->result->reason[0] || (slot == UINT32_MAX ? !o->generated : !ordered(o, slot))) return false;
                    o->generated = true;
                }
                break;
            }
            if (!py_future_annotations(o->c) && !expr(o, st->b, depth + 1)) return false;
            if (o->c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
            {
                if (!st->c && !expr(o, st->a, depth + 1)) return false;
            }
            else
            {
                if (!note(o, "__annotations__")) return false;
                if (!o->legacy)
                {
                    py_table_visitor visitor = {o, table_expression, table_constant};
                    if (!py_tables_annotation(o->s, o->c, st, depth, &visitor)) return false;
                }
            }
            break;
        case PS_IMPORT:
        {
            py_expr *e = st->b;
            py_expr *root = e->kind == PE_TUPLE ? e->a : e;
            if (!root || root->kind != PE_IMPORT || !expr(o, root->a, depth + 1)) return false;
            /* The compiler allocates a fromlist tuple as one constant. Its
             * member strings need not occupy scalar slots until later source
             * uses them, so they cannot advance scalar first-use order here. */
            bool saved = o->atomic_constant;
            o->atomic_constant = true;
            bool fromlist = expr(o, root->b, depth + 1);
            o->atomic_constant = saved;
            if (!fromlist) return false;
            if (e->kind == PE_TUPLE)
            {
                if (!note(o, e->a->text)) return false;
                for (size_t i = 0; i < e->count; i++)
                    if (!note(o, e->items[i]->text) || !expr(o, st->a->items[i], depth + 1)) return false;
            }
            else if (e->kind == PE_IMPORT)
            {
                if (!note(o, e->text)) return false;
                if (e->flags & 4)
                {
                    const char *part = strchr(e->text, '.');
                    while (part)
                    {
                        ++part;
                        size_t length = strcspn(part, ".");
                        char *name = (char *)xdc_arena_alloc(&o->s->arena, length + 1);
                        if (!name) return false;
                        memcpy(name, part, length);
                        name[length] = 0;
                        if (!note(o, name)) return false;
                        part = part[length] ? part + length : NULL;
                    }
                }
                if (!expr(o, st->a, depth + 1)) return false;
            }
            else return false;
            break;
        }
        case PS_FOR:
        {
            unsigned saved_loop = o->with_loop, saved_handlers = o->handler_loop; /* K53 */
            o->with_loop = 0; o->handler_loop = 0;
            bool body = expr(o, st->b, depth + 1)
                /* GET_ANEXT awaits each item. Its initial SEND loads None
                 * after the iterable expression and before target binding. */
                && (!(st->flags & 1) || o->legacy || o->c->view.mode != XXBYTE_PYTHON_MODE(3, 14) || with_none(o))
                && expr(o, st->a, depth + 1)
                /* K83: the 3.6/3.7 async-for handler loads StopAsyncIteration behind the target. */
                && (!(st->flags & 1) || o->c->view.mode > XXBYTE_PYTHON_MODE(3, 7) || note(o, "StopAsyncIteration"))
                && suite(o, st->body, depth + 1);
            o->with_loop = saved_loop; o->handler_loop = saved_handlers;
            if (!body || !suite(o, st->orelse, depth + 1)) return false;
            break;
        }
        case PS_MATCH:
            if (o->pool)
            {
                py_reason(o->c->result, NULL, "scalar-fold allocation through match patterns is not proven");
                return false;
            }
            if (!expr(o, st->a, depth + 1)) return false;
            for (py_stmt *cs = st->body; cs; cs = cs->next)
            {
                bool saved = o->pattern, ok;
                o->pattern = true; /* K86 */
                ok = expr(o, cs->a, depth + 1);
                o->pattern = saved;
                if (!ok || !expr(o, cs->b, depth + 1) || !suite(o, cs->body, depth + 1)) return false;
            }
            break;
        case PS_IF: case PS_WHILE:
        {
            if (!expr(o, st->a, depth + 1)) return false;
            bool dead = o->dead;
            unsigned saved_loop = o->with_loop, saved_handlers = o->handler_loop; /* K53 */
            if (st->kind == PS_WHILE) o->with_loop = 0, o->handler_loop = 0;
            if (st->kind == PS_IF && st->a->kind == PE_NAME && (st->a->flags & 1) && !strcmp(st->a->text, "False")) o->dead = true;
            bool body = suite(o, st->body, depth + 1);
            o->with_loop = saved_loop; o->handler_loop = saved_handlers;
            if (!body) return false;
            o->dead = dead;
            if (!suite(o, st->orelse, depth + 1)) return false;
            break;
        }
        default:
        {
            bool unwinds = o->c->view.mode == XXBYTE_PYTHON_MODE(3, 14)
                && (st->kind == PS_RETURN ? o->with_depth != 0 : (st->kind == PS_BREAK || st->kind == PS_CONTINUE) && o->with_loop != 0);
            /* K53: a return/break/continue inside a named handler unwinds its cleanup. */
            unwinds = unwinds || py_k53_handler_unwinds(o->s, o->c, st, o->handler_depth, o->handler_loop);
            /* Unwind order of a with inside or around a try/finally is not modelled. */
            if (unwinds && o->pending_finally) return false;
            bool literal = unwinds && (py_k53_folded_return(o->c, st) || literal_return(o->s, st)); /* K53 */
            if (literal && !with_none(o)) return false;
            if (!expr(o, st->a, depth + 1) || !expr(o, st->b, depth + 1) || !expr(o, st->c, depth + 1)) return false;
            if (unwinds && !literal && !with_none(o)) return false;
        }
            if ((st->kind == PS_RETURN || st->kind == PS_BREAK || st->kind == PS_CONTINUE) && o->pending_finally
                && o->c->view.mode != XXBYTE_PYTHON_MODE(3, 6) && o->c->view.mode != XXBYTE_PYTHON_MODE(3, 7)) /* K74: pending exits run the one finally suite */
            {
                py_stmt *saved = o->pending_finally;
                o->pending_finally = NULL;
                if (!suite(o, saved, depth + 1)) return false;
                o->pending_finally = saved;
            }
            break;
        }
    }
    return true;
}
bool py_scope_global_shadow(py_source *s, const py_code *c, uint32_t slot, bool *shadow)
{
    xxbyte_python_object object;
    const char *name;
    *shadow = false;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], slot, &object) != XXBYTE_STATUS_OK
        || !(name = py_text(s, object, false))) return false;
    size_t parent = c->parent;
    for (unsigned depth = 0; parent < s->count; depth++)
    {
        if (depth == 64 || !s->print_work) return false;
        --s->print_work;
        const py_code *scope = s->codes + parent;
        if (!scope->class_body && !scope->type_scope && !scope->type_class && (scope->view.metadata.flags & 1))
            for (uint32_t local = 0; local < scope->view.metadata.fast_count; local++)
            {
                if (!s->print_work) return false;
                --s->print_work;
                if (!(scope->kinds[local] & (32 | 64))) continue;
                const char *binding = py_text(s, scope->locals[local], false);
                if (!binding) return false;
                if (!strcmp(binding, name)) { *shadow = true; return true; }
            }
        parent = scope->parent;
    }
    return true;
}
/* A folded leading if False can retain both its test in slot zero and
 * its NOP in 3.14. A nonlocal alone would lose the former. Keep the NOP
 * as a guarded pass only when its constant is otherwise unused. */
static bool folded_capture_guard(py_source *s, const py_code *c)
{
    const py_op *ops = c->norm.ops;
    xxbyte_python_object first;
    xxbyte_python_object_desc d;
    if (c->exception_count || !c->first || c->first->kind != PS_PASS || c->first->flags
        || c->norm.count < 4 || ops[0].id != XXBYTE_PYTHON_ID_COPY_FREE_VARS || !ops[0].arg
        || ops[1].id != XXBYTE_PYTHON_ID_RESUME || ops[2].id != XXBYTE_PYTHON_ID_NOP
        || !c->view.metadata.const_count || (c->view.metadata.flags & 0x4000000u)
        || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &first) != XXBYTE_STATUS_OK
        || xxbyte_python_object_info(s->file, first, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_FALSE)
        return false;
    for (size_t i = 3; i < c->norm.count; ++i)
    {
        if (!s->work) return false;
        --s->work;
        if ((ops[i].flags & PY_JUMP) || (ops[i].id == XXBYTE_PYTHON_ID_LOAD_CONST && !ops[i].arg)) return false;
    }
    return true;
}
static bool scope_order(py_source *s, py_code *c, bool legacy, bool map_keys)
{
    const char *scope_name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    c->dead_capture_guard = false;
    if (scope_name && !strcmp(scope_name, "<lambda>"))
        for (size_t op = 0; op < c->norm.count; op++)
            if (c->norm.ops[op].id == XXBYTE_PYTHON_ID_LOAD_GLOBAL)
            {
                bool shadow;
                if (!py_scope_global_shadow(s, c, c->norm.ops[op].arg, &shadow)) return false;
                if (shadow)
                {
                    py_reason(c->result, NULL, "lambda global read conflicts with an enclosing lexical binding");
                    return false;
                }
            }
    if (!c->norm.generator)
        for (uint32_t slot = 0; slot < c->view.metadata.fast_count; slot++)
            if (c->kinds[slot] & 128)
            {
                bool referenced = false;
                const char *free_name = py_text(s, c->locals[slot], false);
                if (!free_name) return false;
                for (size_t op = 0; op < c->norm.count; op++)
                {
                    if (!s->work) return false;
                    --s->work;
                    uint32_t id = c->norm.ops[op].id;
                    if (c->norm.ops[op].arg == slot && (id == XXBYTE_PYTHON_ID_LOAD_DEREF
                        || id == XXBYTE_PYTHON_ID_STORE_DEREF || id == XXBYTE_PYTHON_ID_DELETE_DEREF
                        || id == XXBYTE_PYTHON_ID_LOAD_CLOSURE || id == XXBYTE_PYTHON_ID_LOAD_CLASSDEREF
                        || ((c->class_body || c->annotation_owner) && id == XXBYTE_PYTHON_ID_LOAD_FROM_DICT_OR_DEREF)
                        || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && (id == XXBYTE_PYTHON_ID_LOAD_FAST
                            || id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK)))) referenced = true;
                    if (!strcmp(free_name, "__class__") && (id == XXBYTE_PYTHON_ID_LOAD_GLOBAL || id == XXBYTE_PYTHON_ID_LOAD_NAME
                        || id == XXBYTE_PYTHON_ID_LOAD_FAST || id == XXBYTE_PYTHON_ID_LOAD_FAST_CHECK || id == XXBYTE_PYTHON_ID_LOAD_DEREF))
                    {
                        xxbyte_python_object name;
                        const char *text;
                        if (id == XXBYTE_PYTHON_ID_LOAD_GLOBAL || id == XXBYTE_PYTHON_ID_LOAD_NAME)
                        {
                            if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_NAMES], c->norm.ops[op].arg, &name) != XXBYTE_STATUS_OK) return false;
                        }
                        else
                        {
                            if (c->norm.ops[op].arg >= c->view.metadata.fast_count) return false;
                            name = c->locals[c->norm.ops[op].arg];
                        }
                        if (!(text = py_text(s, name, false))) return false;
                        if (!strcmp(text, "super")) referenced = true;
                    }
                }
                if (!referenced)
                {
                    /* Class annotation functions and generic methods can capture
                     * this namespace even without a direct source reference. */
                    if (((c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->annotation_owner)
                            || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 12) && c->type_scope))
                        && !strcmp(free_name, "__classdict__") && py314_class_namespace(s, c, slot)) continue;
                    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 14)
                        || (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && !folded_capture_guard(s, c)))
                    {
                        py_reason(c->result, NULL, "metadata-only free variable has no proven source reference");
                        return false;
                    }
                    if (!py_binding_metadata_nonlocals(s, c, NULL)) return false;
                    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14)) c->dead_capture_guard = true;
                }
            }
    /* Established 3.12 and legacy straight-line lowering retain instruction
     * order, including their dedicated assertion idioms. Region lifting and
     * the installed release variants need an additional traversal-order proof.
     * A legacy compiler's table order is not inferred from a newer compiler. */
    bool region = c->exception_count != 0;
    for (size_t i = 0; i < c->norm.count; i++)
        if ((c->norm.ops[i].flags & PY_JUMP) && !((c->norm.ops[i].flags & PY_COND)
                && i + 1 < c->norm.count && c->norm.ops[i + 1].id == XXBYTE_PYTHON_ID_LOAD_ASSERTION_ERROR))
            region = true;
    if (!region && (c->view.mode == XXBYTE_PYTHON_MODE(3, 12) || c->view.mode <= XXBYTE_PYTHON_MODE(3, 9))) return true;
    name_order order = {0};
    order.s = s;
    order.legacy = legacy;
    c->table_failure = 0;
    order.c = c;
    order.static_slot = UINT32_MAX;
    order.late_tuples = c->late_tuples;
    if (c->late_tuples)
    {
        uint32_t first_late = c->view.metadata.const_count;
        while (first_late > 0 && c->late_tuples[first_late - 1]) --first_late;
        order.late_next = first_late;
    }
    order.map_keys = map_keys;
    order.k53_handlers = py_k53_handler_model(s, c); /* K53 */
    /* 3.14 folds constants after code generation, so straight-line
     * instruction order no longer proves the constant table order. */
    order.check_constants = c->exception_count != 0 || (!legacy && c->table_seeds != NULL)
        || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && !c->class_body);
    uint32_t count = c->view.metadata.name_count;
    order.seen = (uint8_t *)xdc_arena_alloc(&s->arena, count ? count : 1);
    if (!order.seen) return false;
    memset(order.seen, 0, count);
    uint32_t parameters = (uint32_t)c->view.metadata.argcount + (uint32_t)c->view.metadata.kwonlyargcount
        + ((c->view.metadata.flags & 4) ? 1u : 0u) + ((c->view.metadata.flags & 8) ? 1u : 0u);
    order.locals = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.fast_count + 1);
    if (!order.locals || parameters > c->view.metadata.fast_count) return false;
    memset(order.locals, 0, (size_t)c->view.metadata.fast_count + 1);
    memset(order.locals, 1, parameters);
    order.next_local = parameters;
    /* The compiler generates __static_attributes__ at the end of a class
     * body. If the suite also uses that tuple (often empty), its first
     * LOAD_CONST does not prove when the compiler allocated the slot. */
    if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->class_body && c->static_attributes)
    {
        order.static_slot = py314_pool_find(s, c, c->static_attributes);
        if (order.static_slot == UINT32_MAX - 1) return false;
    }
    bool static_seen = false;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *op = c->norm.ops + i;
        if (op->flags & PY_JUMP) order.check_constants = true;
        if (order.static_slot != UINT32_MAX && op->id == XXBYTE_PYTHON_ID_LOAD_CONST && op->arg == order.static_slot)
        {
            if (static_seen) order.check_constants = true;
            static_seen = true;
        }
    }
    if (!order.check_constants && c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->class_body)
        for (uint32_t i = 0; i < c->view.metadata.const_count && !order.check_constants; ++i)
        {
            xxbyte_python_object object;
            xxbyte_python_object_desc d;
            if (!s->work || xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &object) != XXBYTE_STATUS_OK
                || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
            --s->work;
            order.check_constants = d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET;
        }
    if (order.check_constants)
    {
        order.constants = (uint8_t *)xdc_arena_alloc(&s->arena, (size_t)c->view.metadata.const_count + 1);
        if (!order.constants) return false;
        memset(order.constants, 0, (size_t)c->view.metadata.const_count + 1);
        /* The complete annotation protocol proof owns constant zero (2),
         * which belongs to the format guard before the recovered dictionary. */
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 14) && c->annotation_owner && c->view.metadata.const_count)
            order.constants[0] = 1, order.next_constant = 1;
        /* 3.14 reserves slot zero only for a real docstring (CO_HAS_DOCSTRING);
         * otherwise it is the first constant in compiler order. */
        if (c != s->codes + s->root && !c->class_body
            && (c->view.mode < XXBYTE_PYTHON_MODE(3, 14) || (c->view.metadata.flags & 0x4000000u)))
            order.constants[0] = 1, order.next_constant = 1, order.generated = true;
        if (c->dead_capture_guard && !bool_constant(&order, false)) return false;
        if (!py_k68_pool_begin(s, c, order.constants, &order.pool)) return false;
        if (c->view.mode == XXBYTE_PYTHON_MODE(3, 6))
        {
            /* The peephole folder appends tuple display constants after
             * source operands. Reserve only the trailing tuple suffix;
             * scalar traversal is still checked in exact source order. */
            for (uint32_t slot = c->view.metadata.const_count; slot;)
            {
                xxbyte_python_object object;
                xxbyte_python_object_desc d;
                if (!s->work) return false;
                --s->work;
                if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], --slot, &object) != XXBYTE_STATUS_OK
                    || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
                if (d.kind != XXBYTE_PYTHON_OBJECT_TUPLE
                    && !(d.kind == XXBYTE_PYTHON_OBJECT_FROZENSET && py_history62_frozen_active(s, c, object))) break;
                order.constants[slot] = 1;
            }
            py_fold36_seed(s, c, order.constants);
        }
        if (c->class_body)
        {
            bool inline_comp = false;
            for (size_t i = 0; i < c->norm.count; i++)
                inline_comp |= c->norm.ops[i].id == XXBYTE_PYTHON_ID_LOAD_FAST_AND_CLEAR;
            if (inline_comp)
            {
            const char *hidden = c->view.metadata.fast_count ? py_text(s, c->locals[0], false) : NULL;
            bool saved_hidden = false;
            for (size_t i = 0; i < c->norm.count; i++)
                saved_hidden |= c->norm.ops[i].id == XXBYTE_PYTHON_ID_LOAD_FAST_AND_CLEAR && !c->norm.ops[i].arg;
            if (!hidden || strcmp(hidden, ".0") || !saved_hidden || !(c->kinds[0] & 32)) return false;
            order.locals[0] = 1;
            order.next_local = 1;
            for (py_stmt *st = c->first; st; st = st->next)
                if (st->kind == PS_IF || st->kind == PS_FOR || st->kind == PS_WHILE || st->kind == PS_TRY) return false;
            }
            else if (c->view.metadata.local_count) return false;
            if (!constant(&order, c->class_qual_constant, 0)
                || (c->class_line_constant && !constant(&order, c->class_line_constant, 0))) return false;
        }
    }
    if (c->class_body && (!note(&order, "__name__") || !note(&order, "__module__") || !note(&order, "__qualname__")
            || (c->view.mode >= XXBYTE_PYTHON_MODE(3, 13) && !note(&order, "__firstlineno__")))) return false;
    uint32_t module_child = 0, module_none = 0;
    bool module_annotations = py314_module_tables(c, &module_child, &module_none);
    if (c->release314 && c->release314->module_annotations
        && (!order.check_constants || !note(&order, "__conditional_annotations__"))) return false;
    if ((c == s->codes + s->root || (c->class_body && order.check_constants))
        && c->first && c->first->kind == PS_EXPR && c->first->a->kind == PE_CONST)
    {
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_info(s->file, c->first->a->object, &d) != XXBYTE_STATUS_OK) return false;
        if (d.kind == XXBYTE_PYTHON_OBJECT_STR && !note(&order, "__doc__")) return false;
    }
    if (module_annotations)
    {
        /* Implicit None follows the deferred function's generation, even
         * though the function is stored before the module body executes. */
        if (module_none > module_child) order.constants[module_none] = 1;
    }
    if (!suite(&order, c->first, 0)) return false;
    if (module_annotations)
    {
        xxbyte_python_object object;
        if (module_none < module_child && !order.constants[module_none]) return false;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], module_child, &object) != XXBYTE_STATUS_OK
            || !constant(&order, object, 0) || !note(&order, "__annotate__")) return false;
    }
    if (order.deferred_none && !constant(&order, order.deferred_none, 0)) return false;
    if (!c->first && c->return_value && !expr(&order, c->return_value, 0)) return false;
    if (c->class_body)
    {
        if (c->class_annotate && c->class_annotate <= s->count && (!constant(&order, s->codes[c->class_annotate - 1].view.object, 0)
                || !note(&order, "__annotate_func__"))) return false;
        if (c->static_attributes && (!constant(&order, c->static_attributes, 0) || !note(&order, "__static_attributes__"))) return false;
        /* 3.14 stores __classdictcell__ before __classcell__. */
        if (c->class_dict_slot && !note(&order, "__classdictcell__")) return false;
        for (uint32_t i = 0; i < c->view.metadata.fast_count; i++) if (c->kinds[i] & 64)
        {
            const char *text = py_text(s, c->locals[i], false);
            if (text && !strcmp(text, "__class__") && !note(&order, "__classcell__")) return false;
        }
    }
    /* 3.14 keeps slot zero even when unused: it must be the first constant
     * the recovered source generates, or the implicit-return None. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 14) && order.check_constants && c->view.metadata.const_count && !order.constants[0])
    {
        xxbyte_python_object first;
        xxbyte_python_object_desc d;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &first) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, first, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_NONE) return false;
    }
    bool r1 = order.next == count, r2 = order.next_local == c->view.metadata.local_count;
    bool r3 = !order.late_tuples || order.late_next == c->view.metadata.const_count;
    bool r4 = py_k68_pool_finish(order.pool);
    bool r5 = legacy || py_tables_complete(s, c, order.constants);
    return r1 && r2 && r3 && r4 && r5;
}

/* 3.10-3.13 peephole folding appends constant scalar tuples created for
 * function defaults and constant annotations to the constant pool as a
 * suffix in source order. Prove the suffix consists solely of flat scalar
 * tuples; the traversal still has to encounter each slot in suffix order. */
static uint8_t *late_tuple_suffix(py_source *s, py_code *c)
{
    int first = py_k42_late_tuple_start(s, c);
    if (first < 0 || !c || !c->view.metadata.const_count
        || c->view.mode < XXBYTE_PYTHON_MODE(3, 10) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13)) return NULL;
    uint32_t count = c->view.metadata.const_count;
    if ((uint32_t)first >= count) return NULL;
    uint8_t *mask = (uint8_t *)xdc_arena_alloc(&s->arena, count + 1);
    if (!mask) return NULL;
    memset(mask, 0, count + 1);
    for (uint32_t i = (uint32_t)first; i < count; i++) mask[i] = 1;
    return mask;
}

/* 3.12/3.13 compile `while 1:` and `while True:` to the same loop instructions.
 * The constant pool still records the chosen spelling: `while 1:` allocates
 * the integer one in source order (usually shared with a later `return 1`),
 * while `while True:` allocates no condition constant. Recovered loops use
 * `while True:`; when the pool retains integer one before the first body
 * constant, retry the table proof with the equivalent `while 1:` spelling. */
typedef struct while_one_edit { py_stmt *st; py_expr *saved; } while_one_edit;
#define WHILE_ONE_EDITS 64u
static bool while_one_collect(py_source *s, py_stmt *st, py_stmt **loops, unsigned *count, unsigned depth)
{
    if (depth > 64) return false;
    for (; st; st = st->next)
    {
        if (!s->work) return false;
        --s->work;
        if (st->kind == PS_WHILE && st->a && st->a->kind == PE_NAME && (st->a->flags & 1)
            && st->a->text && !strcmp(st->a->text, "True"))
        {
            if (*count == WHILE_ONE_EDITS) return false;
            loops[(*count)++] = st;
        }
        if (!while_one_collect(s, st->body, loops, count, depth + 1)
            || !while_one_collect(s, st->orelse, loops, count, depth + 1)
            || !while_one_collect(s, st->finalbody, loops, count, depth + 1)) return false;
        for (py_handler *h = st->handlers; h; h = h->next)
            if (!while_one_collect(s, h->body, loops, count, depth + 1)) return false;
    }
    return true;
}
static void while_one_restore(while_one_edit *edits, unsigned count)
{
    while (count)
    {
        --count;
        edits[count].st->a = edits[count].saved;
    }
}
static bool while_one_tables(py_source *s, py_code *c)
{
    if (c->view.mode != XXBYTE_PYTHON_MODE(3, 12) && c->view.mode != XXBYTE_PYTHON_MODE(3, 13)) return false;
    if (c->result->reason[0] || c->table_failure != 1) return false;
    xxbyte_python_object one = 0;
    bool found = false;
    for (uint32_t slot = 0; slot < c->view.metadata.const_count && !found; slot++)
    {
        xxbyte_python_object object;
        xxbyte_python_object_desc d;
        if (!s->work) return false;
        --s->work;
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], slot, &object) != XXBYTE_STATUS_OK
            || xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK) return false;
        if ((d.kind == XXBYTE_PYTHON_OBJECT_INT || d.kind == XXBYTE_PYTHON_OBJECT_LONG)
            && (d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && d.int64_value == 1)
        {
            one = object;
            found = true;
        }
    }
    if (!found) return false;
    py_stmt *loops[WHILE_ONE_EDITS];
    unsigned count = 0;
    if (!while_one_collect(s, c->first, loops, &count, 0) || !count) return false;
    while_one_edit edits[WHILE_ONE_EDITS];
    for (unsigned i = 0; i < count; i++)
    {
        py_expr *spelling = py_constant(s, one);
        if (!spelling)
        {
            while_one_restore(edits, i);
            return false;
        }
        spelling->first_op = loops[i]->a->first_op;
        edits[i] = (while_one_edit){loops[i], loops[i]->a};
        loops[i]->a = spelling;
    }
    xxdecompiler_unit_code_result saved_result = *c->result;
    uint32_t saved_failure = c->table_failure, saved_expected = c->table_expected, saved_actual = c->table_actual;
    uint32_t saved_legacy = c->table_legacy;
    bool saved_gain = c->table_gain, ok = false;
    for (unsigned attempt = 0; attempt < 4 && !ok; attempt++)
    {
        bool legacy = attempt < 2, map_keys = (attempt & 1u) != 0;
        if (attempt == 1 && c->exception_count && (c->view.metadata.flags & 1u)) continue;
        if (attempt == 3 && c->exception_count && (c->view.metadata.flags & 1u)) continue;
        *c->result = saved_result;
        if (s->work && s->arena.status == XXDECOMPILER_OK && scope_order(s, c, legacy, map_keys))
        {
            c->table_legacy = legacy ? 2u : 1u;
            ok = true;
        }
    }
    if (!ok)
    {
        while_one_restore(edits, count);
        *c->result = saved_result;
        c->table_failure = saved_failure;
        c->table_expected = saved_expected;
        c->table_actual = saved_actual;
        c->table_legacy = saved_legacy;
        c->table_gain = saved_gain;
    }
    return ok;
}
/* Preserve the established traversal, then try bounded allocation alternatives. */
bool py_scope_order(py_source *s, py_code *c)
{
    if (!py_k78_cleanup_constants(s, c)) return false;
    c->table_legacy = scope_order(s, c, true, false) ? 2 : 1;
    if (c->table_legacy != 2 && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK
        && scope_order(s, c, true, true)
        && !(c->exception_count && (c->view.metadata.flags & 1u))) c->table_legacy = 2;
    if (c->table_legacy == 2 && !c->table_gain) return py_legacy_proof_lines(s, c);
    size_t available = s->work, cap = available / 4;
    if (cap > 262144u) cap = 262144u;
    if (!cap) return false;
    s->work = cap;
    bool ok = scope_order(s, c, false, false);
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
    {
        ok = scope_order(s, c, false, true);
        if (ok && c->exception_count && (c->view.metadata.flags & 1u))
        {
            c->dict_scope_pending = true;
            ok = false;
        }
    }
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
    {
        size_t saved_work = s->work;
        uint32_t saved_failure = c->table_failure, saved_expected = c->table_expected, saved_actual = c->table_actual;
        uint8_t *late = late_tuple_suffix(s, c);
        if (late)
        {
            c->late_tuples = late;
            ok = scope_order(s, c, false, false);
            if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
                ok = scope_order(s, c, false, true);
            c->late_tuples = NULL;
            if (!ok)
            {
                s->work = saved_work;
                c->table_failure = saved_failure; c->table_expected = saved_expected; c->table_actual = saved_actual;
            }
        }
    }
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
        ok = py_allocation_order(s, c, scope_order);
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
        ok = py_k68_fold_tables(s, c, scope_order);
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
        ok = py_k59_fold_tables(s, c, scope_order);
    if (!ok && s->k91_folds && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
        ok = py_k91_fold_tables(s, c, scope_order); /* K91 */
    if (!ok && !c->result->reason[0] && s->work && s->arena.status == XXDECOMPILER_OK)
        ok = while_one_tables(s, c);
    bool limited = !s->work;
    s->work = available - (cap - s->work);
    if (limited) { c->table_failure = 4; c->table_expected = (uint32_t)cap; }
    return ok && !limited && py_legacy_proof_lines(s, c);
}
