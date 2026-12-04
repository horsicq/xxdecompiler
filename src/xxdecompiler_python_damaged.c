/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
/* Facts of damaged or hand-edited code objects that structured recovery took
 * for granted (job K27, found by the damaged-pyc generator). Each check only
 * refuses; none of them recovers anything. Compiler output never fails one
 * (measured over the installed 3.6 to 3.13 standard libraries). */
#include "xxdecompiler_python_damaged.h"
#include "xxdecompiler_python_review314.h"
#include "xxdecompiler_python_review_legacy.h"
#include <stdlib.h>
#include <string.h>
#define OP(n) XXBYTE_PYTHON_ID_##n

static int constants_status(py_source *, py_code *);

static bool slot_zero(py_source *s, const py_code *c, xxbyte_python_object_kind *kind)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    if (!c->view.metadata.const_count || !c->view.members[XXBYTE_PYTHON_CODE_CONSTS])
        return false;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK ||
        xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK)
        return false;
    *kind = d.kind;
    return true;
}

/* qualname == prefix + separator + name, where the prefix and separator
 * come from the enclosing code: nothing at module level, "<parent>." in a
 * class body, "<parent>.<locals>." in a function. */
static bool qualified(const char *qualname, const char *prefix, const char *separator, const char *name)
{
    size_t a = strlen(prefix), b = strlen(separator);
    return strlen(qualname) == a + b + strlen(name) && !strncmp(qualname, prefix, a) && !strncmp(qualname + a, separator, b) &&
           !strcmp(qualname + a + b, name);
}

bool py_damaged_qualname(py_source *s, size_t parent, size_t child, const char *qualname)
{
    const py_code *c = s->codes + child;
    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name || !qualname || parent >= s->count)
        return false;
    /* 3.10 passes a class body the short class name; the body itself stores
     * the qualified one. */
    if (parent == s->root || !(c->view.metadata.flags & 1u))
        return !strcmp(qualname, name);
    const py_code *p = s->codes + parent;
    /* CPython adds ".<locals>" below a function or lambda, not below a
     * class body or a comprehension. */
    const char *pname = py_text(s, p->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    bool comprehension = pname && (!strcmp(pname, "<listcomp>") || !strcmp(pname, "<setcomp>") || !strcmp(pname, "<dictcomp>") ||
                                   !strcmp(pname, "<genexpr>"));
    return p->qualname && qualified(qualname, p->qualname, (p->view.metadata.flags & 1u) && !comprehension ? ".<locals>." : ".", name);
}

/* co_names, local, cell and free names are distinct within their own tuple
 * (3.11+: within co_localsplusnames). Printing by name would merge two slots. */
static bool distinct_names(py_source *s, py_code *c)
{
    static const xxbyte_python_code_field fields[] = {XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, XXBYTE_PYTHON_CODE_VARNAMES,
                                                      XXBYTE_PYTHON_CODE_CELLVARS, XXBYTE_PYTHON_CODE_FREEVARS,
                                                      XXBYTE_PYTHON_CODE_NAMES};
    for (size_t f = 0; f < sizeof(fields) / sizeof(fields[0]); f++)
    {
        xxbyte_python_object tuple = c->view.members[fields[f]];
        xxbyte_python_object_desc d;
        if (!tuple || xxbyte_python_object_info(s->file, tuple, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_TUPLE)
            continue;
        if (d.count > 4096)
            return false;
        const char **names = (const char **)xdc_arena_alloc(&s->arena, (d.count ? d.count : 1) * sizeof(*names));
        if (!names)
            return false;
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object item;
            if (xxbyte_python_object_child(s->file, tuple, i, &item) != XXBYTE_STATUS_OK || !(names[i] = py_text(s, item, false)))
                return false;
            for (uint32_t j = 0; j < i; j++)
                if (!strcmp(names[i], names[j]))
                    return false;
        }
    }
    return true;
}

bool py_damaged_dotted(const char *text, uint32_t level)
{
    char part[256];
    if (!text)
        return false;
    if (!*text)
        return level > 0;
    for (const char *p = text;;)
    {
        size_t n = strcspn(p, ".");
        if (!n || n >= sizeof(part))
            return false;
        memcpy(part, p, n);
        part[n] = 0;
        if (!py_identifier(part))
            return false;
        if (!p[n])
            return true;
        p += n + 1;
    }
}

/* Constant slot zero is a UTF-8 string holding an encoded surrogate. */
static bool surrogate_text(py_source *s, const py_code *c)
{
    xxbyte_python_object object;
    xxbyte_python_object_desc d;
    const uint8_t *p;
    if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], 0, &object) != XXBYTE_STATUS_OK ||
        xxbyte_python_object_info(s->file, object, &d) != XXBYTE_STATUS_OK || d.kind != XXBYTE_PYTHON_OBJECT_STR ||
        (d.flags & (XXBYTE_PYTHON_OBJECT_ASCII | XXBYTE_PYTHON_OBJECT_LATIN1)) ||
        xxbyte_python_string_bytes(s->file, object, 0, d.count, &p) != XXBYTE_STATUS_OK)
        return false;
    for (uint32_t i = 0; i + 1 < d.count; i++)
        if (p[i] == 0xedu && p[i + 1] >= 0xa0u && p[i + 1] <= 0xbfu)
            return true;
    return false;
}

bool py_damaged_code(py_source *s, py_code *c)
{
    /* Pre-wordcode uses the release-local adapter's pool/scope proofs. */
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 6)) return true;
    if (!py314_review_input(s, c)) return false;
    if (!py_review_legacy_input(s, c)) return false;
    if (!py_damaged_end(s, c))
    {
        py_reason(c->result, NULL, "the last instruction falls off the end of the code");
        return false;
    }
    if (!py_damaged_constant_displays(s, c))
    {
        py_reason(c->result, NULL, "list or set display of constants that the compiler folds into a tuple");
        return false;
    }
    if (!py_damaged_extended_args(s, c))
    {
        py_reason(c->result, NULL, "EXTENDED_ARG prefix the compiler never writes");
        return false;
    }
    if (!py_damaged_resume(s, c))
    {
        py_reason(c->result, NULL, "RESUME does not end the prologue or restarts the code");
        return false;
    }
    if (!py_damaged_entry_locals(s, c))
    {
        py_reason(c->result, NULL, "entry block loads an unbound local without LOAD_FAST_CHECK");
        return false;
    }
    int constants = constants_status(s, c);
    if (constants < 0)
    {
        py_reason(c->result, NULL, "co_consts duplicate check exhausted its work budget");
        return false;
    }
    if (!constants)
    {
        py_reason(c->result, NULL, "a constant repeats in co_consts; the compiler allocates one slot per constant");
        return false;
    }
    if (!distinct_names(s, c))
    {
        py_reason(c->result, NULL, "co_names, local, cell or free variable names repeat or are not text");
        return false;
    }

    /* 3.14 no longer reserves a function/lambda slot zero. Its explicit
     * docstring flag is checked by py_proof_code instead. */
    if (c->view.mode >= XXBYTE_PYTHON_MODE(3, 14)) return true;

    const char *name = py_text(s, c->view.members[XXBYTE_PYTHON_CODE_NAME], false);
    xxbyte_python_object_kind kind = XXBYTE_PYTHON_OBJECT_NULL;
    bool has_slot;
    if (!name || !(c->view.metadata.flags & 1u))
        return true;
    has_slot = slot_zero(s, c, &kind);
    /* A lambda keeps the compiler's reserved None in slot zero on every
     * release (3.10 to 3.13 is also checked by py_proof_code). */
    if (!strcmp(name, "<lambda>"))
    {
        if (has_slot && kind == XXBYTE_PYTHON_OBJECT_NONE)
            return true;
        py_reason(c->result, NULL, "lambda constant slot zero is not the compiler's reserved None");
        return false;
    }
    if (name[0] == '<')
        return true;
    /* A def statement's slot zero is its docstring or None. 3.12+ type
     * parameter bounds and alias values are functions without that slot. */
    if (c->parent != SIZE_MAX && c->parent < s->count)
    {
        const char *parent = py_text(s, s->codes[c->parent].view.members[XXBYTE_PYTHON_CODE_NAME], false);
        if (!parent || !strncmp(parent, "<generic parameters of ", 23))
            return true;
    }
    if (has_slot && kind == XXBYTE_PYTHON_OBJECT_STR && c->view.mode == XXBYTE_PYTHON_MODE(3, 13) && surrogate_text(s, c))
    {
        /* 3.13 cleans docstrings at compile time and cannot encode a lone
         * surrogate there: no source produces this docstring. */
        py_reason(c->result, NULL, "3.13 docstring holds a lone surrogate the compiler cannot produce");
        return false;
    }
    if (has_slot && (kind == XXBYTE_PYTHON_OBJECT_NONE || kind == XXBYTE_PYTHON_OBJECT_STR))
        return true;
    py_reason(c->result, NULL, "function docstring slot holds neither a string nor the compiler's reserved None");
    return false;
}

static size_t pairs_count(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    if (!e)
        return 0;
    if (e->kind == PE_TUPLE)
        return e->count;
    if (e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK &&
        d.kind == XXBYTE_PYTHON_OBJECT_TUPLE)
        return d.count;
    return SIZE_MAX;
}

static const char *pair_key(py_source *s, py_expr *e, size_t index)
{
    xxbyte_python_object child;
    if (e->kind == PE_TUPLE)
        return index < e->count && e->items[index] && e->items[index]->kind == PE_CONST ? py_text(s, e->items[index]->object, false)
                                                                                           : NULL;
    if (xxbyte_python_object_child(s->file, e->object, (uint32_t)index, &child) != XXBYTE_STATUS_OK)
        return NULL;
    return py_text(s, child, false);
}

/* The position at which the compiler evaluates the annotation (or keyword-
 * only default) of parameter name, measured with the installed 3.6 to 3.14
 * compilers: ordinary positional parameters, then positional-only ones
 * (3.8 to 3.14 visit args before posonlyargs), then *args, keyword-only
 * parameters, **kwargs and "return" last. co_varnames stores keyword-only
 * names before the variadic ones. SIZE_MAX: no such printed parameter, the
 * name is ambiguous, or the work budget ran out. */
size_t py_damaged_parameter_rank(py_source *s, py_code *c, const char *name, bool keyword_only)
{
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t args = (size_t)m->argcount, kw = (size_t)m->kwonlyargcount, posonly = (size_t)m->posonlyargcount;
    size_t var = (m->flags & 4u) ? 1 : 0, vkw = (m->flags & 8u) ? 1 : 0;
    size_t total = args + kw + var + vkw, rank = SIZE_MAX;
    if (m->argcount < 0 || m->kwonlyargcount < 0 || m->posonlyargcount < 0 || posonly > args)
        return SIZE_MAX;
    if (!keyword_only && !strcmp(name, "return"))
        return total;
    for (size_t slot = keyword_only ? args : 0; slot < (keyword_only ? args + kw : total); slot++)
    {
        if (!s->print_work)
            return SIZE_MAX;
        --s->print_work;
        py_expr *p = py_name(s, c, XXBYTE_PYTHON_CODE_LOCALSPLUS_NAMES, (uint32_t)slot);
        if (!p || strcmp(p->text, name))
            continue;
        if (rank != SIZE_MAX)
            return SIZE_MAX;
        rank = slot < args ? (slot >= posonly ? slot - posonly : args - posonly + slot)
             : slot < args + kw ? slot + var
             : var && slot == args + kw ? args
                                        : args + kw + var;
    }
    return rank;
}

bool py_damaged_signature(py_source *s, py_expr *fn, bool lambda)
{
    py_code *c = s->codes + fn->code;
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t n = pairs_count(s, fn->c), previous = 0;
    if (m->argcount < 0 || m->kwonlyargcount < 0 || m->posonlyargcount < 0 || m->posonlyargcount > m->argcount)
        return false;
    /* Every annotation names a printed parameter or "return" (a lambda has
     * none), and the keys follow the order in which the compiler evaluates
     * the printed parameters' annotations: a reordered or repeated key would
     * print source that evaluates the annotations in another order. */
    if (fn->c)
    {
        if (n == SIZE_MAX || n % 2 || (lambda && n))
            return false;
        for (size_t i = 0; i < n; i += 2)
        {
            const char *key = pair_key(s, fn->c, i);
            size_t rank = key ? py_damaged_parameter_rank(s, c, key, false) : SIZE_MAX;
            if (rank == SIZE_MAX || (i && rank <= previous))
                return false;
            previous = rank;
        }
    }
    /* Keyword-only defaults: keyword-only parameters, once each, in the
     * printed (co_varnames) order the compiler evaluates them in. */
    if (fn->b)
    {
        if (fn->b->kind != PE_DICT || fn->b->count % 2)
            return false;
        for (size_t i = 0; i + 1 < fn->b->count; i += 2)
        {
            py_expr *key = fn->b->items[i];
            const char *text = key && key->kind == PE_CONST ? py_text(s, key->object, false) : NULL;
            size_t rank = text ? py_damaged_parameter_rank(s, c, text, true) : SIZE_MAX;
            if (rank == SIZE_MAX || (i && rank <= previous))
                return false;
            previous = rank;
        }
    }
    return true;
}

static bool is_none_const(py_source *s, const py_expr *e)
{
    xxbyte_python_object_desc d;
    return e && e->kind == PE_CONST && xxbyte_python_object_info(s->file, e->object, &d) == XXBYTE_STATUS_OK &&
           d.kind == XXBYTE_PYTHON_OBJECT_NONE;
}

/* The from-list constant is the tuple of exactly the printed names, in
 * order ("*" for a star import). */
static bool fromlist_is(py_source *s, const py_expr *fromlist, const py_expr *const *items, const char *single, size_t count)
{
    xxbyte_python_object_desc d;
    if (!fromlist || fromlist->kind != PE_CONST || xxbyte_python_object_info(s->file, fromlist->object, &d) != XXBYTE_STATUS_OK ||
        d.kind != XXBYTE_PYTHON_OBJECT_TUPLE || d.count != count)
        return false;
    for (uint32_t i = 0; i < count; i++)
    {
        xxbyte_python_object item;
        const char *text, *want = items ? (items[i] ? items[i]->text : NULL) : single;
        if (!want || xxbyte_python_object_child(s->file, fromlist->object, i, &item) != XXBYTE_STATUS_OK ||
            !(text = py_text(s, item, false)) || strcmp(text, want))
            return false;
    }
    return true;
}

bool py_damaged_import(py_source *s, const py_stmt *st)
{
    const py_expr *e = st ? st->b : NULL;
    if (!e)
        return false;
    if (e->kind == PE_TUPLE)
    {
        const py_expr *root = e->a;
        if (!root || root->kind != PE_IMPORT || !py_damaged_dotted(root->text, root->arg) || !st->a || st->a->count != e->count)
            return false;
        for (size_t i = 0; i < e->count; i++)
            if (!e->items[i] || !py_identifier(e->items[i]->text) || !st->a->items[i] || !py_identifier(st->a->items[i]->text))
                return false;
        return fromlist_is(s, root->b, (const py_expr *const *)e->items, NULL, e->count);
    }
    if (e->kind == PE_IMPORT && (e->flags & 2))
        return py_damaged_dotted(e->text, e->arg) && fromlist_is(s, e->b, NULL, "*", 1);
    if (e->kind == PE_IMPORT_FROM)
    {
        const py_expr *root = e->a;
        return root && root->kind == PE_IMPORT && py_damaged_dotted(root->text, root->arg) && py_identifier(e->text) && st->a &&
               py_identifier(st->a->text) && fromlist_is(s, root->b, NULL, e->text, 1);
    }
    if (e->kind != PE_IMPORT)
        return true; /* other release-specific shapes keep their own checks */
    /* import a.b [as c]: a None from-list and an absolute module name. */
    if (e->arg || !*e->text || !py_damaged_dotted(e->text, 0) || !is_none_const(s, e->b) || !st->a ||
        !py_identifier(st->a->text))
        return false;
    /* IMPORT_NAME 'a.b' returns the top-level package a. Only the proven
     * IMPORT_FROM extraction (flag 4) binds the submodule, so without it the
     * target must be the first component: "import a.b" binds a. An
     * undotted "import a as c" binds the module itself under any name. */
    size_t root = strcspn(e->text, ".");
    return !e->text[root] || (e->flags & 4) || (strlen(st->a->text) == root && !strncmp(st->a->text, e->text, root));
}

/* The last instruction never falls off the end of the code: CPython's
 * compiler always ends with a return, raise, re-raise or unconditional jump
 * (measured over the installed 3.6 to 3.13 standard libraries). Decoded from
 * the raw bytecode, independent of the normalizer's generator handling. */
bool py_damaged_end(py_source *s, py_code *c)
{
    const xxbyte_python_code_view *v = &c->view;
    uint32_t off = 0, last = 0;
    (void)s;
    while (off < v->metadata.code_size)
    {
        xxbyte_instruction ins;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + off, v->metadata.code_size - off, off, &ins) != XXBYTE_STATUS_OK ||
            !ins.size || ins.size > v->metadata.code_size - off)
            return false;
        last = ins.id;
        off += ins.size;
    }
    return last == OP(RETURN_VALUE) || last == OP(RETURN_CONST) || last == OP(RAISE_VARARGS) || last == OP(RERAISE) ||
           last == OP(JUMP_FORWARD) || last == OP(JUMP_ABSOLUTE) || last == OP(JUMP_BACKWARD) || last == OP(JUMP_BACKWARD_NO_INTERRUPT);
}

/* 3.11 to 3.13: after the prologue (MAKE_CELL, COPY_FREE_VARS,
 * RETURN_GENERATOR, POP_TOP) comes RESUME at the start (oparg 0); every
 * later RESUME follows a yield or await (oparg & 3 is 1 to 3). Decoded from
 * the raw bytecode. */
bool py_damaged_resume(py_source *s, py_code *c)
{
    const xxbyte_python_code_view *v = &c->view;
    uint32_t off = 0;
    bool started = false;
    (void)s;
    if (v->mode < XXBYTE_PYTHON_MODE(3, 11) || v->mode > XXBYTE_PYTHON_MODE(3, 13))
        return true;
    while (off < v->metadata.code_size)
    {
        xxbyte_instruction ins;
        uint64_t arg;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + off, v->metadata.code_size - off, off, &ins) != XXBYTE_STATUS_OK ||
            !ins.size || ins.size > v->metadata.code_size - off)
            return false;
        off += ins.size;
        arg = ins.operand_count ? (uint64_t)ins.operands[0].value : 0;
        if (!started)
        {
            if (ins.id == OP(RESUME))
            {
                if (arg & 3u)
                    return false;
                started = true;
            }
            else if (ins.id != OP(MAKE_CELL) && ins.id != OP(COPY_FREE_VARS) && ins.id != OP(RETURN_GENERATOR) && ins.id != OP(POP_TOP))
                return false;
        }
        else if (ins.id == OP(RESUME) && !(arg & 3u))
            return false;
    }
    return started;
}

/* 3.12 and 3.13: in the entry block the compiler loads a local that is not a
 * parameter and was not stored before with LOAD_FAST_CHECK. A plain
 * LOAD_FAST there names a slot that only a damaged argument count left
 * unbound. The scan stops at the first jump, stop, jump or handler target,
 * deletion or LOAD_FAST_AND_CLEAR, so it never guesses about merges. */
bool py_damaged_entry_locals(py_source *s, py_code *c)
{
    const xxbyte_python_code_object *m = &c->view.metadata;
    size_t limit = c->norm.count, params;
    uint8_t *stored;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 12) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13) || !c->norm.count)
        return true;
    if (m->argcount < 0 || m->kwonlyargcount < 0)
        return false;
    params = (size_t)m->argcount + (size_t)m->kwonlyargcount + ((m->flags & 4u) ? 1 : 0) + ((m->flags & 8u) ? 1 : 0);
    for (size_t i = 0; i < c->norm.count; i++)
        if ((c->norm.ops[i].flags & (PY_JUMP | PY_SETUP)) && c->norm.ops[i].target < limit)
            limit = c->norm.ops[i].target;
    for (size_t i = 0; i < c->exception_count; i++)
        if (c->exceptions[i].target < limit)
            limit = c->exceptions[i].target;
    stored = (uint8_t *)xdc_arena_alloc(&s->arena, m->fast_count ? m->fast_count : 1);
    if (!stored)
        return false;
    memset(stored, 0, m->fast_count ? m->fast_count : 1);
    for (size_t i = 0; i < limit; i++)
    {
        const py_op *p = c->norm.ops + i;
        if (p->id == OP(DELETE_FAST) || p->id == OP(LOAD_FAST_AND_CLEAR))
            break;
        if (p->id == OP(STORE_FAST) || p->id == OP(LOAD_FAST_CHECK))
        {
            if (p->arg < m->fast_count)
                stored[p->arg] = 1;
        }
        /* 3.13 loads cells with LOAD_FAST to build a closure tuple. */
        else if (p->id == OP(LOAD_FAST) && p->arg < m->fast_count && p->arg >= params && !stored[p->arg] &&
                 !(c->kinds && (c->kinds[p->arg] & 0xc0u)))
            return false;
        if (p->flags & (PY_JUMP | PY_STOP | PY_SETUP))
            break;
    }
    return true;
}

/* Constant identity as the compiler's constant table sees it: same type and
 * value (floats by bits, tuples element-wise, code objects by object). The
 * hash orders candidates; equal hashes are compared exactly. Strings compare
 * by their marshal bytes and frozensets only by object, which can miss a
 * duplicate but never invents one. */
typedef struct const_slot
{
    uint64_t hash;
    xxbyte_python_object object;
} const_slot;

static uint64_t mix(uint64_t h, uint64_t v)
{
    return h ^ (v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2));
}

static bool const_hash(py_source *s, xxbyte_python_object o, unsigned depth, size_t *work, uint64_t *out)
{
    xxbyte_python_object_desc d;
    uint64_t h;
    if (!*work || depth > 64 || xxbyte_python_object_info(s->file, o, &d) != XXBYTE_STATUS_OK)
        return false;
    --*work;
    h = mix(0x5bd1e995u, (uint64_t)d.kind);
    switch (d.kind)
    {
    case XXBYTE_PYTHON_OBJECT_INT:
    case XXBYTE_PYTHON_OBJECT_LONG:
        /* 'i' and 'l' both load as int: hash the value, not the kind. */
        h = mix(mix(0x51ed27u, d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64), (uint64_t)d.int64_value);
        if (!(d.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64))
            h = mix(h, o);
        break;
    case XXBYTE_PYTHON_OBJECT_FLOAT:
    case XXBYTE_PYTHON_OBJECT_COMPLEX:
        h = mix(mix(h, d.real_bits), d.imag_bits);
        break;
    case XXBYTE_PYTHON_OBJECT_STR:
    case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *p;
        if (xxbyte_python_string_bytes(s->file, o, 0, d.count, &p) != XXBYTE_STATUS_OK || *work < d.count / 8u)
            return false;
        *work -= d.count / 8u;
        h = mix(h, d.count);
        for (uint32_t i = 0; i < d.count; i++)
            h = (h ^ p[i]) * 0x100000001b3ull;
        break;
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        h = mix(h, d.count);
        for (uint32_t i = 0; i < d.count; i++)
        {
            xxbyte_python_object child;
            uint64_t k;
            if (xxbyte_python_object_child(s->file, o, i, &child) != XXBYTE_STATUS_OK || !const_hash(s, child, depth + 1, work, &k))
                return false;
            h = mix(h, k);
        }
        break;
    case XXBYTE_PYTHON_OBJECT_NONE:
    case XXBYTE_PYTHON_OBJECT_TRUE:
    case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS:
    case XXBYTE_PYTHON_OBJECT_STOPITER:
        break;
    default:
        h = mix(h, o); /* code, frozenset and the rest: by object */
        break;
    }
    *out = h;
    return true;
}

static bool const_equal(py_source *s, xxbyte_python_object a, xxbyte_python_object b, unsigned depth, size_t *work)
{
    xxbyte_python_object_desc x, y;
    if (a == b)
        return true;
    if (!*work || depth > 64 || xxbyte_python_object_info(s->file, a, &x) != XXBYTE_STATUS_OK ||
        xxbyte_python_object_info(s->file, b, &y) != XXBYTE_STATUS_OK)
        return false;
    --*work;
    bool ints = (x.kind == XXBYTE_PYTHON_OBJECT_INT || x.kind == XXBYTE_PYTHON_OBJECT_LONG) &&
                (y.kind == XXBYTE_PYTHON_OBJECT_INT || y.kind == XXBYTE_PYTHON_OBJECT_LONG);
    if (ints)
        return (x.flags & y.flags & XXBYTE_PYTHON_OBJECT_HAS_INT64) && x.int64_value == y.int64_value;
    if (x.kind != y.kind)
        return false;
    switch (x.kind)
    {
    case XXBYTE_PYTHON_OBJECT_NONE:
    case XXBYTE_PYTHON_OBJECT_TRUE:
    case XXBYTE_PYTHON_OBJECT_FALSE:
    case XXBYTE_PYTHON_OBJECT_ELLIPSIS:
    case XXBYTE_PYTHON_OBJECT_STOPITER:
        return true;
    case XXBYTE_PYTHON_OBJECT_FLOAT:
    case XXBYTE_PYTHON_OBJECT_COMPLEX:
        /* NaN is never equal to another float object: CPython keeps both. */
        if (x.real != x.real || x.imag != x.imag)
            return false;
        return x.real_bits == y.real_bits && x.imag_bits == y.imag_bits;
    case XXBYTE_PYTHON_OBJECT_STR:
    case XXBYTE_PYTHON_OBJECT_BYTES:
    {
        const uint8_t *p, *q;
        return x.count == y.count && (x.flags & XXBYTE_PYTHON_OBJECT_LATIN1) == (y.flags & XXBYTE_PYTHON_OBJECT_LATIN1) &&
               xxbyte_python_string_bytes(s->file, a, 0, x.count, &p) == XXBYTE_STATUS_OK &&
               xxbyte_python_string_bytes(s->file, b, 0, y.count, &q) == XXBYTE_STATUS_OK && !memcmp(p, q, x.count);
    }
    case XXBYTE_PYTHON_OBJECT_TUPLE:
        if (x.count != y.count)
            return false;
        for (uint32_t i = 0; i < x.count; i++)
        {
            xxbyte_python_object p, q;
            if (xxbyte_python_object_child(s->file, a, i, &p) != XXBYTE_STATUS_OK ||
                xxbyte_python_object_child(s->file, b, i, &q) != XXBYTE_STATUS_OK || !const_equal(s, p, q, depth + 1, work))
                return false;
        }
        return true;
    default:
        return false;
    }
}

static int const_slot_order(const void *a, const void *b)
{
    const const_slot *x = (const const_slot *)a, *y = (const const_slot *)b;
    if (x->hash != y->hash)
        return x->hash < y->hash ? -1 : 1;
    return x->object < y->object ? -1 : x->object > y->object;
}

/* Kinds whose duplicates a release's own optimizer leaves in co_consts
 * (measured over the installed standard libraries): 3.6's peephole pass
 * appends every folded value (seen: ints, floats, strings, tuples,
 * frozensets), 3.7 to 3.9 fold constant tuples; from 3.10 the table never
 * repeats a constant. */
static bool duplicate_allowed(uint32_t mode, xxbyte_python_object_kind kind)
{
    if (mode == XXBYTE_PYTHON_MODE(3, 6))
        return kind != XXBYTE_PYTHON_OBJECT_NONE && kind != XXBYTE_PYTHON_OBJECT_TRUE && kind != XXBYTE_PYTHON_OBJECT_FALSE &&
               kind != XXBYTE_PYTHON_OBJECT_ELLIPSIS;
    if (mode <= XXBYTE_PYTHON_MODE(3, 9))
        return kind == XXBYTE_PYTHON_OBJECT_TUPLE;
    return false;
}

/* 1: no forbidden duplicate; 0: a constant repeats (or a constant cannot be
 * read); -1: the shared work budget of hashing, pair enumeration and
 * comparison ran out before the pool was decided. */
static int constants_status(py_source *s, py_code *c)
{
    uint32_t n = c->view.metadata.const_count;
    size_t work = 4u * 1024u * 1024u;
    const_slot *slots;
    int status = 1;
    if (n < 2 || c->view.mode < XXBYTE_PYTHON_MODE(3, 6) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13))
        return 1;
    if (n > PY_MAX_OPS)
        return 0;
    slots = (const_slot *)malloc(n * sizeof(*slots));
    if (!slots)
        return -1;
    for (uint32_t i = 0; i < n && status == 1; i++)
        if (xxbyte_python_object_child(s->file, c->view.members[XXBYTE_PYTHON_CODE_CONSTS], i, &slots[i].object) != XXBYTE_STATUS_OK ||
            !const_hash(s, slots[i].object, 0, &work, &slots[i].hash))
            status = work ? 0 : -1;
    if (status == 1)
        qsort(slots, n, sizeof(*slots), const_slot_order);
    for (uint32_t i = 0; status == 1 && i < n; i++)
    {
        xxbyte_python_object_desc d;
        if (i + 1 >= n || slots[i + 1].hash != slots[i].hash)
            continue;
        if (!work)
        {
            status = -1;
            break;
        }
        --work;
        if (xxbyte_python_object_info(s->file, slots[i].object, &d) != XXBYTE_STATUS_OK)
        {
            status = 0;
            break;
        }
        /* A kind the release may repeat needs no partner: an equal constant
         * has the same kind, or is an int/long that is allowed alike. */
        if (duplicate_allowed(c->view.mode, d.kind))
            continue;
        for (uint32_t j = i + 1; j < n && slots[j].hash == slots[i].hash; j++)
        {
            if (!work)
            {
                status = -1;
                break;
            }
            --work; /* every pair is charged, also identical references */
            if (const_equal(s, slots[i].object, slots[j].object, 0, &work))
            {
                status = 0;
                break;
            }
            if (!work)
            {
                status = -1; /* the comparison itself may have run out */
                break;
            }
        }
    }
    free(slots);
    return status;
}

bool py_damaged_constants(py_source *s, py_code *c)
{
    return constants_status(s, c) == 1;
}

/* EXTENDED_ARG prefixes as the compiler writes them (measured over the
 * installed standard libraries): never before an opcode without argument
 * on any release, and from 3.10 never with a zero leading byte (3.6 to 3.9
 * leave one on some jumps after offset relaxation). Raw bytecode. */
bool py_damaged_extended_args(py_source *s, py_code *c)
{
    const xxbyte_python_code_view *v = &c->view;
    uint32_t off = 0, have_argument = v->mode >= XXBYTE_PYTHON_MODE(3, 13) ? 44u : 90u;
    (void)s;
    if (v->mode < XXBYTE_PYTHON_MODE(3, 6) || v->mode > XXBYTE_PYTHON_MODE(3, 13))
        return true;
    while (off < v->metadata.code_size)
    {
        xxbyte_instruction ins;
        uint32_t at = off, prefixes = 0;
        if (xxbyte_decode(XXBYTE_FAMILY_PYTHON, v->mode, v->code + off, v->metadata.code_size - off, off, &ins) != XXBYTE_STATUS_OK ||
            !ins.size || ins.size > v->metadata.code_size - off)
            return false;
        while (at + 2 < off + ins.size && !strcmp(xxbyte_python_opname(v->mode, v->code[at]), "EXTENDED_ARG"))
            at += 2, ++prefixes;
        if (prefixes && (v->code[at] < have_argument || (v->mode >= XXBYTE_PYTHON_MODE(3, 10) && !v->code[off + 1])))
            return false;
        off += ins.size;
    }
    return true;
}

/* 3.9 to 3.13 fold a list or set display of more than two constants into
 * one tuple constant extended into an empty list or set; BUILD_LIST or
 * BUILD_SET of three or more directly loaded constants is never compiler
 * output there, and printing it as a display would compile differently. */
bool py_damaged_constant_displays(py_source *s, py_code *c)
{
    (void)s;
    if (c->view.mode < XXBYTE_PYTHON_MODE(3, 9) || c->view.mode > XXBYTE_PYTHON_MODE(3, 13))
        return true;
    for (size_t i = 0; i < c->norm.count; i++)
    {
        const py_op *p = c->norm.ops + i;
        if ((p->id != OP(BUILD_LIST) && p->id != OP(BUILD_SET)) || p->arg < 3 || p->arg > i || i + 1 >= c->norm.count)
            continue;
        /* A starred display builds its constant prefix and goes on evaluating;
         * only a display that is consumed at once is a complete one. */
        uint32_t next = c->norm.ops[i + 1].id;
        if (next != OP(STORE_NAME) && next != OP(STORE_FAST) && next != OP(STORE_GLOBAL) && next != OP(STORE_DEREF) &&
            next != OP(RETURN_VALUE) && next != OP(POP_TOP))
            continue;
        size_t k = 1;
        while (k <= p->arg && c->norm.ops[i - k].id == OP(LOAD_CONST))
            ++k;
        if (k > p->arg)
            return false;
    }
    return true;
}

/* A def or class statement binds the code object's own co_name (a private
 * "__name" inside a class binds its mangled "_Class__name"). Code stored
 * under another name has no def/class spelling. */
bool py_damaged_def_name(py_source *s, const char *target, const py_expr *e)
{
    const char *name;
    size_t n, t;
    if (!target || !e || e->code >= s->count)
        return false;
    name = py_text(s, s->codes[e->code].view.members[XXBYTE_PYTHON_CODE_NAME], false);
    if (!name) /* field validation already requires a str co_name; nothing to compare */
        return true;
    if (!strcmp(name, target))
        return true;
    n = strlen(name);
    t = strlen(target);
    /* _Class__name: a leading underscore, a class name, then the private name. */
    return n > 2 && name[0] == '_' && name[1] == '_' && !(name[n - 1] == '_' && name[n - 2] == '_') && t > n + 1 &&
           target[0] == '_' && target[1] != '_' && !strcmp(target + t - n, name);
}
